"""Updates a board running the developer version over WiFi, with good firmware and with all kinds of bad.

  python3 test/update_test.py SSID_FILE PASSWORD_FILE [PART...]

Parts, all of them without a choice:
  good         into the other slot and back, everything stored stays (two minutes)
  refused      wrong, damaged, cut and interrupted files (one and a half minutes)
  cuts         the board is reset in the middle and around the first start (three minutes)
  crash        firmware that crashes: before setup(), in it and later (three minutes)
  hang         firmware that hangs or cannot be updated any more (twelve minutes: the board waits for two
               minutes each time)
  reset        reset to factory settings during the trial and in the second slot (four minutes)
  memory       free memory while a file arrives together with a request for the dates (three minutes)

Every image is a copy of .pio/build/dev/firmware.bin with another version, and some with a fault, see
src/device/test_fault.h. This computer plays the browser. Names, addresses, passwords and PINs never
appear in the output. Replaces address and dates on the board. Ends with .pio/build/dev/firmware.bin
running in the first slot, a working connection and without an address.
"""

import contextlib
import hashlib
import http.client
import json
import secrets
import socket
import struct
import sys
import threading
import time
import traceback
from datetime import date, timedelta
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(ROOT / "scripts"))

import board as board_tool  # noqa: E402
from network_test import MEMORY_RESERVE, RESPONSE, StandIn  # noqa: E402
from phone_test import ADDRESS as FORM, SlowPhone  # noqa: E402
from reset_test import RESET, SETTINGS, Tester, assert_erased, reset  # noqa: E402
from settings_test import KEPT, NAME, Browser, log_in, trust  # noqa: E402
from setup_test import SetupFailed, User  # noqa: E402

FIRMWARE = ROOT / ".pio/build/dev/firmware.bin"
STATE = ("uptime_ms", "slot", "online", "wifi_losses", "wifi_reason", "pause_ms", "free", "answering")
PARTS = ("good", "refused", "cuts", "crash", "hang", "reset", "memory")
FAULT = b"tonnenticker-test-fault:"
VERSION_AT, PROJECT_AT = 48, 80
SLOTS = ("app0", "app1")
ROUNDS = 24
ADDRESS = {"street": "Am Markt", "houseNumber": "21", "zip": "28195", "city": "Bremen", "country": "DE"}

started = time.monotonic()


def done(what):
    print(f"{time.monotonic() - started:6.1f} s  {what}", flush=True)


def expect(condition, what):
    if not condition:
        raise SetupFailed(what)


def seal(image):
    """Corrects checksum and hash at the end, as esptool would."""
    at, checksum = 24, 0xEF
    for _ in range(image[1]):
        (size,) = struct.unpack_from("<I", image, at + 4)
        for byte in image[at + 8 : at + 8 + size]:
            checksum ^= byte
        at += 8 + size
    at += 16 - at % 16
    expect(len(image) == at + 32, "The image has another form.")
    image[at - 1] = checksum
    image[at:] = hashlib.sha256(image[:at]).digest()
    return bytes(image)


def firmware(version, fault=0):
    image = bytearray(FIRMWARE.read_bytes())
    image[VERSION_AT : VERSION_AT + 32] = version.encode().ljust(32, b"\0")
    expect(image.count(FAULT) == 1, "No place for a fault.")
    image[image.index(FAULT) + len(FAULT)] = ord("0") + fault
    return seal(image)


def small_image(size=200_000):
    """Passes for Tonnenticker, but is not worth starting."""
    head = bytearray(FIRMWARE.read_bytes()[:288])
    head[1] = 1
    struct.pack_into("<I", head, 28, size)
    image = head + bytes(range(256)) * (size // 256 + 1)
    del image[32 + size :]
    return seal(image + bytes(16 - len(image) % 16 + 32))


class Device:
    def __init__(self, user, ssid, password):
        self.user, self.board = user, user.board
        self.ssid, self.password = ssid, password
        self.browser = None

    def fill(self):
        """Stores a complete setup with a collection that is done. The next daily request is far away."""
        board, now = self.board, int(time.time())
        tomorrow = date.today() + timedelta(1)
        dates = {"paper": {"dates": [str(tomorrow + timedelta(7 * i)) for i in range(4)]}}
        for key, value in {
            "language": "de",
            "address": json.dumps(ADDRESS | {"timeZone": "CET-1CEST,M3.5.0,M10.5.0/3"}, separators=(",", ":")),
            "today": str(date.today()),
            "fetch": f"0 {now} {now + 6 * 86400} 0",
            "done": "",
            "response": json.dumps({"typeMap": {}, "collections": dates}, separators=(",", ":")),
            "settings": "",
        }.items():
            board.save(key, value)
        board.set_wifi(self.ssid, self.password)
        self.user.restart()
        self.connect()
        log_in(self.user, self.browser)
        self.browser.json("/settings", {"reminder_start": "00:00", "color_5": "#aa00aa"})
        self.user.wait_for("Abholung erledigt", seconds=5)
        self.user.tap("Abholung erledigt")
        self.assert_kept()

    def log_in(self):
        if not self.browser.token:
            log_in(self.user, self.browser)

    def connect(self):
        self.board.wait_until_online()
        self.browser = Browser(self.board.request("relay"))
        self.wait_for_page()

    def wait_for_page(self, seconds=60):
        deadline = time.monotonic() + seconds
        while True:
            # 403 while the board is still finding out whether its name is free
            with contextlib.suppress(OSError, http.client.HTTPException, SetupFailed):
                return self.browser.json("/hello")
            expect(time.monotonic() < deadline, "The page does not come back.")
            time.sleep(0.5)

    def assert_kept(self):
        self.user.wait_for("Erledigt", seconds=20)
        self.log_in()
        settings = self.browser.json("/settings")
        expect(settings["reminder_start"] == "00:00", "The reminder starts at another time.")
        expect(settings["bins"][5]["color"] == "#aa00aa", "The colour is lost.")
        expect(settings["address"]["street"] == "Am Markt", "The address is lost.")

    def slot(self):
        return self.board.info()["slot"]

    def upload(self, data, stop_after=None, seconds=120, token=None, origin=f"http://{NAME}", status=200):
        """Sends a file as a browser does. Returns the answer, or the open socket after `stop_after`
        bytes. `token` may replace the one from the login."""
        self.log_in()
        token = self.browser.token if token is None else token
        authorization = f"Authorization: Bearer {token}\r\n" if token else ""
        link = socket.create_connection((self.browser.address, 80), timeout=20)
        link.sendall(
            f"POST /update?{secrets.token_hex(16)} HTTP/1.1\r\nHost: {NAME}\r\nOrigin: {origin}\r\n"
            f"{authorization}Content-Type: application/octet-stream\r\n"
            f"Content-Length: {len(data)}\r\n\r\n".encode()
        )
        link.settimeout(seconds)  # for everything together
        link.sendall(data[:stop_after])
        if stop_after is not None:
            return link
        with link:
            response = http.client.HTTPResponse(link)
            response.begin()
            expect(response.status == status, f"The upload answers {response.status}.")
            return json.loads(response.read() or "null")

    def install(self, version, fault=0):
        """Up to the answer. Seven seconds later comes the restart."""
        since = time.monotonic()
        answer = self.upload(firmware(version, fault))
        expect(answer.get("version") == version, f"Refused: {answer}")
        self.browser.token = ""
        done(f"{version} installed after {time.monotonic() - since:.1f} s")

    def reset(self):
        """Like a power cut, but the flash chip keeps its power."""
        board_tool.reset(self.board.port)

    def wait_for_version(self, version, trial=False, returned=False, seconds=70):
        """Until that is running. The answers before the restart do not count."""
        expected = {"version": version, "trial": trial, "returned": returned}
        deadline = time.monotonic() + seconds
        hello = None
        while time.monotonic() < deadline:
            with contextlib.suppress(OSError, http.client.HTTPException, SetupFailed):
                hello = self.browser.json("/hello")
                hello.pop("session")
                hello.pop("updating")
                if hello == expected:
                    return
            time.sleep(0.5)
        raise SetupFailed(f"Expected {expected}, but got {hello}")

    def assert_untouched(self, before, what):
        time.sleep(0.5)
        hello = self.browser.json("/hello")
        expect(hello == before, f"{what}: the firmware has changed.")
        if not self.user.sees("Erledigt"):
            others = ("Update", "Einstellungen", "Abholung erledigt", "Erledigt?", "WLAN wählen", "Land wählen")
            shown = [text for text in others if self.user.sees(text)]
            raise SetupFailed(f"{what}: the display shows something else: {shown}")


def test_good(device):
    before = device.slot()
    for version in ("7.0.1-test", "7.0.0-test"):  # the second one is older
        expected = SLOTS[device.slot() == SLOTS[0]]
        image = firmware(version)
        result = []
        thread = threading.Thread(target=lambda: result.append(device.upload(image)))
        device.log_in()
        device.board.request("watch-memory")
        since, pause = time.monotonic(), 0
        thread.start()
        device.user.wait_for("Update", seconds=5)
        device.user.wait_for(f"Version {version}", seconds=5)
        while not result:
            expect(thread.is_alive() or result, "The upload has failed.")
            expect(device.user.sees("Update") or device.user.sees("Neustart"), "The display shows something else.")
            info = device.board.info()
            pause = max(int(info["pause_ms"]), pause)
            time.sleep(0.3)
        sent = time.monotonic() - since
        expect(result[0].get("version") == version, f"Refused: {result[0]}")
        expect(device.upload(small_image()).get("problem"), "Another file gets the answer to the first one.")
        device.browser.token = ""
        info = device.board.info()
        done(f"{len(image)} bytes sent and checked in {sent:.1f} s, memory: {info['low_free']} at worst, "
             f"stack {info['app_stack']} left, longest pause {max(pause, int(info['pause_ms']))} ms")
        device.wait_for_version(version, trial=True)
        back = time.monotonic() - since - sent
        expect(device.slot() == expected, "The wrong slot is running.")
        device.assert_kept()
        expect(device.upload(small_image()).get("problem"), "Another update during the trial.")
        device.wait_for_version(version, seconds=75)
        done(f"{version} running in {expected}, back after {back:.1f} s, everything is still there")
        device.reset()
        device.connect()
        device.wait_for_version(version)
        expect(device.slot() == expected, "The slot has changed again.")
    expect(device.slot() == before, "Not in the first slot again.")


def test_refused(device):
    before = device.browser.json("/hello")
    good, small = firmware("7.1.0-test"), small_image()
    own, foreign = f"http://{NAME}", "http://example.com"
    for name, login, origin, status in (("without a login", "", own, 401),
                                        ("with a wrong login", "0" * 32, own, 401),
                                        ("from a foreign page", None, foreign, 403)):
        device.upload(good, token=login, origin=origin, status=status)
        device.assert_untouched(before, name)
        done(f"refused: {name}")
    for number in range(3):  # two that nobody wants must not keep others out
        links = [device.upload(good, 100_000, token="", origin=foreign) for _ in range(2)]
        since = time.monotonic()
        device.assert_untouched(before, "refused twice")
        waited = time.monotonic() - since
        expect(waited < 4, f"The page comes only after {waited:.1f} s.")
        for link in links:
            link.close()
    done(f"refused: two at the same time, the page comes after {waited:.1f} s")
    link = device.upload(good, 300_000)
    device.user.wait_for("Update", seconds=5)
    device.browser.json("/logout", {})
    device.browser.token = ""
    link.sendall(good[300_000:])
    with link:
        response = http.client.HTTPResponse(link)
        response.begin()
        answer = json.loads(response.read())
    expect(answer.get("logged_out"), f"The login ends, but the answer is {answer}")
    device.assert_untouched(before, "log out")
    done("refused: the rest after logging out")
    damaged = bytearray(good)
    damaged[len(good) // 2] ^= 1
    other = bytearray(small)
    other[PROJECT_AT : PROJECT_AT + 32] = b"arduino-lib-builder".ljust(32, b"\0")
    other_chip = bytearray(small)
    other_chip[12] = 9
    factory = b"\xff" * 0x1000 + (FIRMWARE.parent / "bootloader.bin").read_bytes()
    for name, data, problem in (
        ("empty file", b"", "keine Firmware"),
        ("ZIP file", b"PK\x03\x04" + good[:400_000], "keine Firmware"),
        ("whole flash", factory, "keine Firmware"),
        ("boot loader", (FIRMWARE.parent / "bootloader.bin").read_bytes(), "anderes Gerät"),
        ("another project", seal(other), "anderes Gerät"),
        ("another chip", seal(other_chip), "anderes Gerät"),
        ("larger than the slot", good + bytes(400_000), "zu groß"),
        ("cut at 4 KB", good[:4096], "beschädigt"),
        ("cut at 100000 bytes", good[:100_000], "beschädigt"),
        ("with something behind it", small + b"x", "beschädigt"),
        ("one bit wrong", bytes(damaged), "beschädigt"),
    ):
        answer = device.upload(data)
        expect(problem in answer.get("problem", ""), f"{name}: {answer}")
        device.assert_untouched(before, name)
        done(f"refused: {name}")
    for name, end in (("browser closed", socket.socket.close), ("browser silent", lambda _: None)):
        link = device.upload(good, 300_000)
        device.user.wait_for("Update", seconds=5)
        end(link)
        device.user.wait_for("Erledigt", seconds=14)
        device.assert_untouched(before, name)
        link.close()
        done(f"{name}: the display is back, the firmware the same")
    device.reset()
    device.connect()
    expect(device.browser.json("/hello")["version"] == before["version"], "Another version.")
    device.assert_kept()


def test_cuts(device):
    before, version = device.slot(), device.browser.json("/hello")["version"]
    for size in (100_000, 1_000_000):
        link = device.upload(firmware("7.2.0-test"), size)
        device.reset()
        link.close()
        device.connect()
        device.assert_kept()
        expect((device.slot(), device.browser.json("/hello")["version"]) == (before, version), "Changed.")
        done(f"reset after {size} bytes: as before")
    # From the answer on it is the new one that starts. A reset during its trial leads back.
    for number, (moment, seconds) in enumerate((("before the restart", 0.3), ("in the boot loader", 7.4),
                                               ("at the first start", 8.2), ("during the trial", 17))):
        new = f"7.2.{number}-test"
        device.install(new)
        time.sleep(seconds)
        device.reset()
        if number == 0:  # nothing had started yet, so this is the first start
            device.wait_for_version(new, trial=True)
            device.reset()
        device.board.wait_until_online()
        hello = device.wait_for_page()
        if hello["trial"]:  # the reset came before the boot loader had noted the start
            done(f"reset {moment}: starts the new one again")
            device.reset()
        device.wait_for_version(version, returned=True, seconds=90)
        expect(device.slot() == before, "The wrong slot is running.")
        device.assert_kept()
        done(f"reset {moment}: {version} is running again, everything is still there")


def fail(device, faults, phone=False):
    before, version = device.slot(), device.browser.json("/hello")["version"]
    for fault, name in faults:
        device.install(f"7.3.{fault}-test", fault)
        time.sleep(7)  # until the restart
        since = time.monotonic()
        time.sleep(3)
        if phone:  # a hotspot whose page does not work proves nothing
            device.board.tap(160, 60)
            device.user.wait_for("WLAN ändern", seconds=10)
            device.user.tap("WLAN ändern")
            device.user.wait_for("Per Handy einrichten", seconds=10)
            device.user.tap("Per Handy einrichten")
            device.user.wait_for("Kein Hotspot", seconds=10)
        device.wait_for_version(version, returned=True, seconds=170)
        expect(device.slot() == before, "The wrong slot is running.")
        done(f"{name}: {version} is running again after {time.monotonic() - since:.0f} s")
        device.assert_kept()


def test_crash(device):
    fail(device, ((1, "crash before setup()"), (2, "crash in setup()"), (5, "crash after 10 seconds")))


def test_hang(device):
    fail(device, ((3, "sleeps in setup()"), (4, "busy for ever"), (6, "no web server")))
    fail(device, ((6, "no web server, setup with a phone"),), phone=True)


def test_reset(device, areas=(RESET, SETTINGS)):
    tester = Tester(device.board.port, device.ssid, device.password)
    before, version = device.slot(), device.browser.json("/hello")["version"]
    other = SLOTS[before == SLOTS[0]]
    tester.fill()
    device.connect()
    device.install("7.4.0-test")
    device.wait_for_version("7.4.0-test", trial=True)
    # The restart that erases everything also ends the trial, so the previous firmware has to do it.
    tester.hold_reset_button()
    expect(device.slot() == other, "The trial is over already.")
    tester.let_go()
    assert_erased(tester, areas)
    expect(device.slot() == before, "The wrong slot is running.")
    done(f"reset during the trial: {version} has erased everything")

    tester.fill()
    device.connect()
    device.install("7.4.1-test")
    device.wait_for_version("7.4.1-test", seconds=80)
    tester.assert_dates()
    expect(device.slot() == other, "The wrong slot is running.")
    reset(tester, areas)
    expect(device.slot() == other, "The wrong slot is running.")


def test_memory(device):
    """The daily request has begun when a file arrives, while another browser takes its answers slowly."""
    board = device.board
    with open(RESPONSE, "rb") as file:
        server = StandIn(file.read())
    stop = threading.Event()
    thread = threading.Thread(target=server.serve, args=(device.browser.address, stop))
    thread.start()
    lowest = []
    try:
        trust(board, server)
        device.log_in()
        data = small_image(60_000)[:-1] + b"x"  # refused only after the check of the whole image
        authorization = f"Authorization: Bearer {device.browser.token}\r\n"
        for _ in range(ROUNDS):
            count, connections = len(server.requests), server.connections
            server.gate = threading.Event()  # the request waits until the others are there
            board.request("watch-memory")
            # Nine days ago the next request was too far away, so the app asks at once.
            board.set_time(int(time.time()) - 9 * 86400)
            deadline = time.monotonic() + 20
            while server.connections == connections:
                expect(time.monotonic() < deadline, "No request for the dates.")
                time.sleep(0.05)
            board.set_time(int(time.time()))
            slow = SlowPhone(device.browser.address, "/countries", 80, NAME, authorization)
            threading.Timer(1, server.gate.set).start()
            answer = device.upload(data)
            expect("beschädigt" in answer.get("problem", ""), f"Unexpected: {answer}")
            expect(len(server.requests) == count + 1, "The file has not waited for the request.")
            slow.sip()
            expect(slow.received, "The other browser got nothing.")
            slow.socket.close()
            lowest.append(int(board.info()["low_free"]))
    finally:
        stop.set()
        thread.join()
    lowest.sort()
    done(f"{lowest[0]} bytes free at worst, median {lowest[len(lowest) // 2]}, {len(lowest)} rounds")
    expect(lowest[0] >= MEMORY_RESERVE, "Not enough memory.")


def main():
    ssid, password = (Path(name).read_bytes().rstrip(b"\r\n") for name in sys.argv[1:3])
    parts = sys.argv[3:] or PARTS
    if not set(parts) <= set(PARTS):
        sys.exit(__doc__)
    port_name = board_tool.find_port()
    failed = False
    with contextlib.redirect_stdout(None):
        board_tool.flash(port_name, "dev")
    time.sleep(3)
    with board_tool.open_port(port_name) as port, User(port) as user:
        device = Device(user, ssid, password)
        for part in parts:
            try:
                device.fill()
                done(f"--- {part}, in {device.slot()}")
                globals()[f"test_{part}"](device)
                for secret in (ssid, password):
                    expect(secret not in device.browser.heard, "An answer contains a secret.")
            except (SetupFailed, board_tool.BoardError, OSError, http.client.HTTPException) as error:
                lines = [frame.lineno for frame in traceback.extract_tb(error.__traceback__)
                         if frame.filename == __file__]
                # The message of an OSError may contain the address.
                what = f"{type(error).__name__} {error.errno}" if isinstance(error, OSError) else error
                done(f"Failed: {what} (lines {lines})")
                with contextlib.suppress(board_tool.BoardError):
                    info = device.board.info()
                    done("The board: " + ", ".join(f"{key} {info[key]}" for key in STATE))
                failed = True
    with contextlib.redirect_stdout(None):
        board_tool.flash(port_name, "dev")
    with board_tool.open_port(port_name) as port, User(port) as user:
        time.sleep(3)
        for key in KEPT:
            user.board.save(key)
        user.board.set_wifi(ssid, password)
        user.restart()
        user.board.wait_until_online()
    done("Failed" if failed else "All as expected")
    sys.exit(failed)


if __name__ == "__main__":
    main()
