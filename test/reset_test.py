"""Changes the WiFi of a board running the developer version and resets it, by touch like a user.

  python3 test/reset_test.py SSID_FILE PASSWORD_FILE [--memory | --power-cuts | --whole-flash]

Afterwards it reads the flash back over USB and looks for everything that was stored before. The
output only says whether something was found. What it reads stays in memory and never becomes a file.

--memory only measures the memory, opening the WiFi pages while a request for the dates is running.
This computer answers it instead of binable.
--power-cuts resets several times and stops the chip at different moments while it is erasing.
--whole-flash also searches the firmware slots at the end, which takes six minutes more.

Replaces the address and the dates on the board. Ends with a working connection and without them.
"""

import base64
import contextlib
import io
import json
import sys
import threading
import time
from datetime import date, timedelta
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(ROOT / "scripts"))

import board as board_tool  # noqa: E402
from esptool.cmds import detect_chip  # noqa: E402
from esptool.reset import UnixTightReset  # noqa: E402
from network_test import MEMORY_RESERVE, StandIn  # noqa: E402
from setup_test import BACK, SetupFailed, User, wait_for_secret  # noqa: E402

# See partitions.csv
RESET, SETTINGS = (0x9000, 0x5000), (0x3F0000, 0x10000)
WHOLE_FLASH = [(start, 0x20000) for start in range(0, 0x400000, 0x20000)]
SECTOR = 0x1000
MARK = b"Tonnenticker: erase everything"

ADDRESS = {"street": "Am Markt", "houseNumber": "21", "zip": "28195", "city": "Bremen", "country": "DE"}
API_KEY, HOTSPOT = "test-key-reset", "test-hotspot"
HOLD = "Zum Löschen drei Sekunden halten"
LET_GO = "Jetzt loslassen"
# After letting go. The board starts again and erases everything within the first second.
CUTS = (0.05, 0.78, 0.82, 0.86, 0.9)

# What the board does on the WiFi pages during a request. Several times each.
MOMENTS = ("searching", "typing", "searching", "typing", "connecting")
ROUNDS = 20

started = time.monotonic()


def done(what):
    print(f"{time.monotonic() - started:5.1f} s  {what}", flush=True)


def expect(condition, what):
    if not condition:
        raise SetupFailed(what)


class Tester(User):
    def __init__(self, port, ssid, password):
        super().__init__(port)
        self.ssid, self.password = ssid, password
        self.days = [date.today() + timedelta(days) for days in (4, 11, 18, 25)]
        # Whatever is stored, as it would appear in the flash
        self.secrets = {
            "network": ssid,
            "password": password,
            "address": b"Am Markt",
            "town": b"Bremen",
            "time zone": b"TST-2TDT",
            "API key": API_KEY.encode(),
            "hotspot password": HOTSPOT.encode(),
            "dates": str(self.days[0]).encode(),
            "done": b"paper Papier",
        }

    def fill(self):
        """Stores a complete setup. The next daily request is far away, so nobody asks binable."""
        board, now = self.board, int(time.time())
        board.save("language", "de")
        # The time zone is made up, because the firmware itself contains the real ones.
        address = ADDRESS | {"timeZone": "TST-2TDT,M3.5.0/3,M10.5.0/4"}
        board.save("address", json.dumps(address, separators=(",", ":")))
        board.save("api_key", API_KEY)
        board.save("hotspot", HOTSPOT)
        board.save("today", str(date.today()))
        board.save("fetch", f"0 {now} {now + 6 * 86400} 0")
        board.save("done", f"{(self.days[0] - date(1970, 1, 1)).days} paper Papier")
        dates = {"paper": {"dates": [str(day) for day in self.days]}}
        board.save("response", json.dumps({"typeMap": {}, "collections": dates}, separators=(",", ":")))
        board.set_wifi(self.ssid, self.password)
        self.restart()
        self.wait_for("Papier")

    def open_settings(self):
        self.board.tap(160, 20)
        self.wait_for("Einstellungen")

    def assert_dates(self):
        self.wait_for("Papier", seconds=20)

    def hold_reset_button(self):
        self.open_settings()
        self.tap("Auf Werkseinstellungen zurücksetzen")
        self.wait_for(HOLD)
        time.sleep(0.3)
        self.board.touch(*self.board.locate(HOLD))
        self.wait_for(LET_GO)
        time.sleep(1)
        expect(self.sees(LET_GO), "The board has not waited until the finger is lifted.")

    def let_go(self):
        self.board.release()

    def stop_chip(self):
        """Pulls the reset line at once, like a power cut, and leaves the chip in its boot loader."""
        UnixTightReset(self.port)()  # switches both lines at once, otherwise the firmware starts
        time.sleep(0.1)

    def read_flash(self, *areas):
        """Returns the content of each area. The firmware does not run in between.

        The settings contain the password of the WiFi as plain text, so never write this to a file.
        """
        return [self._read_area(*area) for area in areas]

    def _read_area(self, offset, size):
        # 460800 fails too often
        for attempt, baud in enumerate((230400, 230400, 230400, 115200, 115200), 1):
            self.stop_chip()
            self.port.reset_input_buffer()
            timeout = self.port.timeout
            try:
                with contextlib.redirect_stdout(io.StringIO()), contextlib.redirect_stderr(io.StringIO()):
                    chip = detect_chip(self.port, board_tool.BAUD, "no-reset").run_stub()
                    if baud != board_tool.BAUD:
                        chip.change_baud(baud)
                    return chip.read_flash(offset, size)  # compares the checksum
            except KeyboardInterrupt:
                raise KeyboardInterrupt from None  # hides what esptool was just handling, see below
            except Exception as error:  # noqa: BLE001
                # Never its message: esptool puts data it did not expect into it, maybe the password.
                done(f"reading failed: {type(error).__name__} at {baud} baud, attempt {attempt}")
            finally:
                self.port.baudrate, self.port.timeout = board_tool.BAUD, timeout
                self.port.write_timeout = None
        raise SetupFailed("The flash could not be read.")

    def found_in(self, data):
        return [name for name, secret in self.secrets.items() if secret in data]


def change_wifi(tester):
    ssid, password = tester.ssid.decode(), tester.password.decode()
    board = tester.board

    tester.open_settings()
    expect(tester.sees(ssid), "The settings do not show the network.")
    tester.tap("WLAN ändern")
    tester.wait_for("WLAN wählen")
    tester.tap(BACK)
    tester.assert_dates()
    board.wait_until_online()
    done("went back without choosing, dates and connection are still there")

    tester.open_settings()
    tester.tap("WLAN ändern")
    tester.wait_for("WLAN wählen")  # the settings show the name of the network, too
    wait_for_secret(tester, ssid)
    tester.tap(ssid, "the network")
    tester.enter_password("test-xxxxx")
    result = tester.wait_for("Falsches Passwort", "Nicht erreichbar", "Keine Verbindung", seconds=40)
    expect(result == "Falsches Passwort", "Wrong explanation for a wrong password.")
    tester.tap("Anderes WLAN")
    tester.wait_for("WLAN wählen")
    tester.tap(BACK)
    tester.assert_dates()
    board.wait_until_online()
    done("wrong password, then back: connected with the old one again")

    board.request("watch-memory")
    before = int(board.info()["uptime_ms"])
    board.simulate_outage(True)
    time.sleep(1)
    board.skip_time(11 * 60)
    tester.wait_for("WLAN getrennt")
    tester.assert_dates()
    tester.tap("WLAN getrennt")
    wait_for_secret(tester, ssid)
    tester.tap(ssid, "the network")
    tester.enter_password(password)
    tester.wait_for("Papier", seconds=40)
    expect(not tester.sees("WLAN getrennt"), "The notice is still there.")
    expect(int(board.info()["uptime_ms"]) > before, "The board has restarted.")
    board.wait_until_online()
    lowest = int(board.info()["low_free"])
    done(f"router lost, set up again without a restart, free memory {lowest}")
    expect(lowest >= MEMORY_RESERVE, "Not enough memory.")
    tester.restart()
    tester.assert_dates()
    board.wait_until_online()
    done("still there after a restart")


@contextlib.contextmanager
def answering(board, server):
    """The board asks this computer instead of binable, until it restarts."""
    board.wait_until_online()
    address = board.request("relay")
    board.trust(server.root_bundle)
    board.request("stand-in " + base64.b64encode(server.url.encode()).decode())
    stop = threading.Event()
    serving = threading.Thread(target=server.serve, args=(address, stop))
    serving.start()
    try:
        yield
    finally:
        stop.set()
        serving.join()


def measure_memory(tester):
    """The free memory at worst varies by 13 KB between equal rounds, so there have to be many."""
    server = StandIn(b"")
    server.status = 500  # keeps the dates and leads to another request soon
    lowest = {}
    for _ in range(ROUNDS // len(MOMENTS)):
        lowest_of_each(tester, server, lowest)
    for moment, values in lowest.items():
        print(f"Request while {moment}: {min(values)} bytes free, median {sorted(values)[len(values) // 2]}")
    expect(sum(map(len, lowest.values())) == ROUNDS, "Rounds are missing.")
    expect(min(map(min, lowest.values())) >= MEMORY_RESERVE, "Not enough memory.")


def lowest_of_each(tester, server, lowest):
    board, ssid = tester.board, tester.ssid.decode()
    now = int(time.time())
    # The certificate of the stand-in is valid for two days, and after each failure the board waits
    # twice as long. So start again now and then.
    next_request = now + 3600
    board.save("fetch", f"0 {now} {next_request} 0")
    tester.restart()
    with answering(board, server):
        for number, moment in enumerate(MOMENTS):
            # The board connects, then waits for the encryption until everything is in place.
            server.gate = threading.Event()
            connections, count = server.connections, len(server.requests)
            board.set_time(next_request + 1)
            next_request += 1 + 300 * 2**number + 60
            deadline = time.monotonic() + 5
            while server.connections == connections:
                expect(time.monotonic() < deadline, "The board does not ask for the dates.")
            tester.open_settings()
            board.request("watch-memory")
            tester.tap("WLAN ändern")
            tester.wait_for("WLAN wählen")
            if moment != "searching":
                wait_for_secret(tester, ssid)
                tester.tap(ssid, "the network")
                tester.wait_for("Verbinden")
            if moment == "connecting":
                tester.type("test-xyz")
                server.gate.set()
                time.sleep(0.2)
                tester.tap("Verbinden")
                tester.wait_for("Falsches Passwort", "Nicht erreichbar", "Keine Verbindung", seconds=40)
                tester.tap("Anderes WLAN")
            else:
                server.gate.set()
                board.request("redraw")
                deadline = time.monotonic() + 15
                while len(server.requests) == count:
                    expect(time.monotonic() < deadline, "The request does not get through.")
                    time.sleep(0.1)
                time.sleep(0.5)
                if moment == "typing":
                    tester.tap(BACK)
            free = int(board.info()["low_free"])
            tester.wait_for("WLAN wählen")
            tester.tap(BACK)
            tester.assert_dates()
            board.wait_until_online()
            lowest.setdefault(moment, []).append(free)
            done(f"request while {moment}: {free} bytes free at worst")


def assert_erased(tester, areas):
    """Lets the board finish and searches what is left once it shows the first page."""
    tester.wait_for("Deutsch", seconds=10)
    contents = tester.read_flash(*areas)
    found = tester.found_in(b"".join(contents))
    expect(not found, f"Still in the flash: {', '.join(found)}")
    expect(MARK not in contents[0], "The board would erase everything again.")
    board_tool.reset(tester.port)
    tester.wait_for("Deutsch", seconds=10)


def reset(tester, areas):
    contents = tester.read_flash(RESET, SETTINGS)
    missing = set(tester.secrets) - set(tester.found_in(contents[1]))
    expect(not missing, f"The search does not even find what is there: {', '.join(missing)}")
    done(f"found in the flash before: {', '.join(tester.secrets)}")
    board_tool.reset(tester.port)
    tester.wait_for("Papier", seconds=10)

    for _ in range(2):  # in the row of the list and wherever that leads
        tester.open_settings()
        _, row = tester.board.locate("Auf Werkseinstellungen zurücksetzen")
        for _ in range(4):
            tester.board.tap(240, row)  # where the red button comes up
        tester.wait_for("Alles entfernen")
        point = tester.board.locate(HOLD)
        for _ in range(4):
            tester.board.tap(*point)
        tester.tap("Abbrechen")
        tester.tap(BACK)
        tester.assert_dates()
    done("taps alone do nothing")

    tester.hold_reset_button()
    tester.board.touch(160, 60)  # slides off at the last moment
    time.sleep(0.2)
    tester.board.release()
    tester.wait_for(HOLD)
    tester.tap("Abbrechen")
    tester.tap(BACK)
    tester.assert_dates()
    done("sliding off does nothing either")

    tester.open_settings()
    tester.tap("Auf Werkseinstellungen zurücksetzen")
    tester.wait_for(HOLD)
    time.sleep(0.3)
    for held in (0.3, 3.5):
        tester.board.touch(*tester.board.locate(HOLD))
        time.sleep(held)
        tester.board.lose_touch_chip()
        time.sleep(5)
        expect(tester.sees(HOLD), "The board takes a silent touch chip for a finger.")
        tester.board.release()
        time.sleep(1)
        expect(tester.sees(HOLD), "The board takes a silent touch chip for a confirmation.")
    tester.tap("Abbrechen")
    tester.tap(BACK)
    tester.assert_dates()
    done("a touch chip that does not answer confirms nothing")

    tester.hold_reset_button()
    tester.let_go()
    since = time.monotonic()
    tester.wait_for("Deutsch", seconds=10)
    done(f"reset, first page after {time.monotonic() - since:.1f} s")
    assert_erased(tester, areas)
    done("nothing found in the flash afterwards")


def cut_power(tester):
    interrupted = 0
    for cut in CUTS:
        tester.fill()
        tester.hold_reset_button()
        tester.let_go()
        time.sleep(cut)
        tester.stop_chip()
        mark, settings = tester.read_flash(RESET, SETTINGS)
        found, marked = tester.found_in(settings), MARK in mark
        blank = sum(settings[i : i + SECTOR] == b"\xff" * SECTOR for i in range(0, len(settings), SECTOR))
        interrupted += marked
        what = f"cut after {cut:.2f} s: mark {'there' if marked else 'missing'}, "
        what += f"{len(found)} of {len(tester.secrets)} found, {blank} of 16 sectors blank"
        board_tool.reset(tester.port)
        if not marked and found:  # too early
            expect(len(found) == len(tester.secrets), what)
            tester.wait_for("Papier", seconds=10)
            done(what + " -> nothing lost")
            continue
        assert_erased(tester, (RESET, SETTINGS))
        done(what + " -> erased by the next start")
    expect(interrupted, "No cut came while the board was erasing.")


def main():
    ssid, password = (Path(name).read_bytes().rstrip(b"\r\n") for name in sys.argv[1:3])
    with board_tool.open_port(board_tool.find_port()) as port, Tester(port, ssid, password) as tester:
        failed = True
        try:
            if "--power-cuts" in sys.argv:
                cut_power(tester)
            elif "--memory" in sys.argv:
                tester.fill()
                measure_memory(tester)
            else:
                tester.fill()
                done("set up")
                change_wifi(tester)
                reset(tester, [RESET] + (WHOLE_FLASH if "--whole-flash" in sys.argv else [SETTINGS]))
            failed = False
        except (SetupFailed, board_tool.BoardError) as error:
            print(f"Failed: {error}", flush=True)
        finally:
            board_tool.reset(port)
            time.sleep(2)
            for key in ("address", "api_key", "hotspot", "fetch", "response", "done", "today", "settings"):
                tester.board.save(key)
            tester.board.release()
            tester.board.save("language", "de")
            tester.board.set_wifi(ssid, password)
            tester.restart()
            tester.board.wait_until_online()
        sys.exit(failed)


if __name__ == "__main__":
    main()
