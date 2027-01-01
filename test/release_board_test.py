"""Takes the published firmware on a board from an erased flash to the dates, and proves that its
test functions are missing.

  python3 test/release_board_test.py SITE SSID_FILE PASSWORD_FILE [--by-hand]

Needs the site from build_flasher.py, a built developer version, a network in reach and the
internet. Asks binable once, for the town hall in Bremen. Erases the whole board.

Nobody can touch or read the display of the published firmware over USB, that is the point of it. So
the WiFi arrives with Improv, and language and address are stored by the developer version, which is
on the board only for that moment and never fetches anything. With --by-hand, a person enters both at the
display instead. In the end the developer version shows what the published one has stored.

Name and password never appear in the output. The picture is captures/release-dates.png. Ends with the
developer version and a working connection, but without the address.
"""

import contextlib
import http.client
import json
import sys
import time
import zlib
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(ROOT / "scripts"))

import board as board_tool  # noqa: E402
import flasher_test  # noqa: E402
from flasher_test import check, done  # noqa: E402
from improv_client import READY, Improv, ImprovError  # noqa: E402
from reset_test import SETTINGS, Tester  # noqa: E402
from setup_test import SetupFailed  # noqa: E402

ADDRESS = {"street": "Am Markt", "houseNumber": "21", "zip": "28195", "city": "Bremen", "country": "DE",
           "timeZone": "CET-1CEST,M3.5.0,M10.5.0/3"}
BINS = ("Restmüll", "Papier", "Bio", "Wertstoff", "Weihnachtsbaum")  # whichever comes next
# One of each kind, all of them harmless. The developer version has to answer every one.
COMMANDS = ("info", "screen-checksum", "pixels 0 1", "pin", "fetch-result", "touch-test 0", "release",
            "locate-text " + board_tool.encode(b"Deutsch"))
MARKER = b"stored-by-a-test-command"


def frames(commands):
    """The same lines Board.request() sends."""
    for number, command in enumerate(commands, 1):
        prefix, body = b"%d " % number, command.encode()
        yield b"\n@%s%08x %s\n" % (prefix, zlib.crc32(prefix + body), body)


def answers(port, commands, seconds=1.0):
    """Returns how many of these commands get an answer, each tried three times."""
    answered = 0
    for frame in frames(commands):
        received = b""
        for _ in range(3):
            port.write(frame)
            deadline = time.monotonic() + seconds
            while time.monotonic() < deadline and not board_tool.ANSWER.search(received):
                received += port.read(max(1, port.in_waiting))
            if board_tool.ANSWER.search(received):
                answered += 1
                break
    return answered


def check_no_test_functions(port):
    check(answers(port, (*COMMANDS, "save probe " + MARKER.decode())) == 0,
          "The published firmware answers a test command.")
    done(f"none of {len(COMMANDS) + 1} test commands gets an answer")


def erase(port_name):
    for baud in (460800, 115200):
        command = [sys.executable, "-m", "esptool", "--chip", "esp32", "--port", port_name]
        if board_tool.run_masked([*command, "--baud", str(baud), "erase-flash"]) == 0:
            return
    raise ImprovError("Erasing failed.")


def start(port):
    board_tool.reset(port)
    time.sleep(0.5)
    port.reset_input_buffer()


def store_address(port_name):
    """Returns where the board is in the network. Never print it."""
    board_tool.flash(port_name, "dev")
    with board_tool.open_port(port_name) as port:
        board = board_tool.Board(port)
        board.wait_until_online()
        # Used after the next start only, and then the published firmware runs.
        board.save("language", "de")
        board.save("address", json.dumps(ADDRESS, separators=(",", ":")))
        return board.request("relay")


def check_page(address, version):
    """The web page at home belongs to the published firmware and keeps the address to itself."""
    def ask(path):
        connection = http.client.HTTPConnection(address, timeout=8)
        with contextlib.closing(connection):
            connection.request("GET", path)
            response = connection.getresponse()
            return response.status, response.read()

    deadline = time.monotonic() + 90
    while True:
        try:
            status, hello = ask("/hello")
            break
        except OSError:
            check(time.monotonic() < deadline, "The web page is out of reach.")
            time.sleep(2)
    check(status == 200 and json.loads(hello)["version"] == version, "Another version is running.")
    check(ask("/settings")[0] == 401, "The settings are open to everybody.")
    done("web page there, with the right version and nothing without a PIN")


def run(port_name, site, ssid, password, by_hand):
    erase(port_name)
    manifest = flasher_test.flash(port_name, site)
    done("whole flash erased, published files flashed")
    with board_tool.open_port(port_name) as port:
        start(port)
        improv = Improv(port)
        check(improv.state() == READY, "An erased board must not know a network.")
        check(improv.info()[:2] == [manifest["name"], manifest["version"]], "Another version is running.")
        check_no_test_functions(port)
        flasher_test.test_improv(improv, ssid, password)
        flasher_test.check_secrets(improv, ssid, password)

    if by_hand:
        input("At the display: Deutsch, Deutschland, 28195, Am Markt, 21, Prüfen.\n"
              "Press Enter here as soon as it shows the dates. ")
    else:
        address = store_address(port_name)
        flasher_test.flash(port_name, site)
        with board_tool.open_port(port_name) as port:
            start(port)
        done("language and address stored, published firmware again")
        check_page(address, manifest["version"])
        time.sleep(45)  # for the time and the dates, which nobody can see from here

    with board_tool.open_port(port_name) as port:
        check_no_test_functions(port)
        tester = Tester(port, ssid, password)
        (stored,) = tester.read_flash(SETTINGS)
        check(b"Am Markt" in stored, "The address is not stored.")
        check(b'"dates":["20' in stored, "The published firmware has not stored any dates.")
        check(MARKER not in stored, "A test command has stored something.")
        done("the published firmware itself has fetched and stored the dates")

    board_tool.flash(port_name, "dev")
    with board_tool.open_port(port_name) as port:
        tester = Tester(port, ssid, password)
        tester.wait_for(*BINS, seconds=20)
        picture = ROOT / "captures/release-dates.png"
        picture.parent.mkdir(exist_ok=True)
        picture.write_bytes(board_tool.png(tester.board.screenshot()))
        check(answers(port, COMMANDS) == len(COMMANDS), "The test commands themselves do not work.")
        done(f"display with these dates: {picture.relative_to(ROOT)}. The developer version answers "
             "the same commands")
        for key in ("address", "fetch", "response", "done", "today"):
            tester.board.save(key)
        tester.restart()


def main():
    arguments = [argument for argument in sys.argv[1:] if argument != "--by-hand"]
    if len(arguments) != 3:
        sys.exit(__doc__)
    site = Path(arguments[0])
    ssid, password = (Path(name).read_bytes().rstrip(b"\r\n") for name in arguments[1:])
    run(board_tool.find_port(), site, ssid, password, "--by-hand" in sys.argv)


if __name__ == "__main__":
    try:
        main()
    except (ImprovError, SetupFailed, board_tool.BoardError) as error:
        sys.exit(f"Failed: {error}")
