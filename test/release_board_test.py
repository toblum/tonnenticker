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
developer version and a working connection, but without the address. If it fails before that, the board
stays as it is at that moment.
"""

import contextlib
import functools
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
# One of each kind, all of them harmless. The developer version has to carry out every one.
COMMANDS = ("info", "screen-checksum", "pixels 0 1", "pin", "fetch-result", "touch-test 0", "release",
            "locate-text " + board_tool.encode(b"Deutsch"))
MARKER = b"stored-by-a-test-command"
SAVE = "save probe " + MARKER.decode()  # a key the firmware does not know
LONGEST_WAIT = 50  # seconds, the board answers after a request for the dates, see web_server.cpp


def frames(commands):
    """The same lines Board.request() sends."""
    for number, command in enumerate(commands, 1):
        prefix, body = b"%d " % number, command.encode()
        yield b"\n@%s%08x %s\n" % (prefix, zlib.crc32(prefix + body), body)


def send(port, commands, pattern, seconds=1.0):
    """Returns the first match after each command or None, each tried three times."""
    matches = []
    for number, frame in enumerate(frames(commands), 1):
        match = None
        for _ in range(3):
            port.write(frame)
            received, deadline = b"", time.monotonic() + seconds
            while time.monotonic() < deadline and not match:
                received += port.read(max(1, port.in_waiting))
                match = pattern(received, number)
            if match:
                break
        matches.append(match)
    return matches


def any_answer(received, _):
    """Whatever looks like one, even an error or damaged."""
    return board_tool.ANSWER.search(received)


def success(received, number):
    """Only a complete line that belongs to this command, is undamaged and starts with ok."""
    for line in received.split(b"\n")[:-1]:
        match = board_tool.ANSWER.search(line)
        if match and int(match[1]) == number:
            intact = zlib.crc32(b"%d " % number + match[3]) == int(match[2], 16)
            return match if intact and match[3].split(b" ")[0] == b"ok" else None
    return None


def check_no_test_functions(port):
    commands = (*COMMANDS, SAVE)
    check(not any(send(port, commands, any_answer)), "The published firmware answers a test command.")
    done(f"none of {len(commands)} test commands gets an answer")


def check_test_functions(port):
    """The same commands, otherwise the silence of the published firmware would prove nothing."""
    commands = (*COMMANDS, SAVE)
    failed = [command.split()[0] for command, match in
              zip(commands, send(port, commands, success), strict=True) if not match]
    check(not failed, f"The developer version does not carry out: {', '.join(failed)}")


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
    def ask(path, seconds):
        connection = http.client.HTTPConnection(address, timeout=seconds)
        with contextlib.closing(connection):
            connection.request("GET", path)
            response = connection.getresponse()
            return response.status, response.read()

    deadline = time.monotonic() + 90
    while True:
        try:
            status, hello = ask("/hello", 8)
            break
        except OSError:
            check(time.monotonic() < deadline, "The web page is out of reach.")
            time.sleep(2)
    check(status == 200 and json.loads(hello)["version"] == version, "Another version is running.")
    check(ask("/settings", LONGEST_WAIT)[0] == 401, "The settings are open to everybody.")
    done("web page there, with the right version and nothing without a PIN")


def clean_up(tester):
    """Returns what did not work. Tries everything and raises nothing that hides an earlier problem."""
    steps = {"start the board": lambda: board_tool.reset(tester.port)}
    for key in ("probe", "address", "fetch", "response", "done", "today"):
        steps[f"remove {key}"] = functools.partial(tester.board.save, key)
    steps["start it again"] = tester.restart
    left = []
    for name, step in steps.items():
        try:
            step()
        except (board_tool.BoardError, OSError):
            left.append(name)
        if step is steps["start the board"]:
            time.sleep(2)
    if left:
        done(f"Cleaning up is incomplete, these steps failed: {', '.join(left)}")
    return left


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
    with board_tool.open_port(port_name) as port, Tester(port, ssid, password) as tester:
        try:
            tester.wait_for(*BINS, seconds=20)
            picture = ROOT / "captures/release-dates.png"
            picture.parent.mkdir(exist_ok=True)
            picture.write_bytes(board_tool.png(tester.board.screenshot()))
            done(f"display with these dates: {picture.relative_to(ROOT)}")
            check_test_functions(port)
            (stored,) = tester.read_flash(SETTINGS)
            check(MARKER in stored, "The command to store something does nothing.")
            done("the developer version carries out the same commands, its marker is in the flash")
        finally:
            left = clean_up(tester)
        check(not left, "The test itself went well, but cleaning up did not.")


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
    except (OSError, http.client.HTTPException) as error:  # its message may contain the address
        sys.exit(f"Failed: {type(error).__name__} {getattr(error, 'strerror', None) or ''}")
