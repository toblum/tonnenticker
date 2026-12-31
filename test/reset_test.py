"""Changes the WiFi of a board running the developer version and resets it, by touch like a user.

  python3 test/reset_test.py SSID_FILE PASSWORD_FILE [--power-cuts | --whole-flash]

Afterwards it reads the flash back over USB and looks for everything that was stored before. The
output only says whether something was found. The copy of the flash is deleted at once.

--power-cuts resets several times and stops the chip at different moments while it is erasing.
--whole-flash also searches the firmware slots at the end, which takes four minutes more.

Replaces the address and the dates on the board. Ends with a working connection and without them.
"""

import json
import subprocess
import sys
import tempfile
import time
from datetime import date, timedelta
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(ROOT / "scripts"))

import board as board_tool  # noqa: E402
from esptool.reset import UnixTightReset  # noqa: E402
from setup_test import BACK, SetupFailed, User, wait_for_secret  # noqa: E402

# See partitions.csv
RESET, SETTINGS = (0x9000, 0x5000), (0x3F0000, 0x10000)
WHOLE_FLASH = [(start, 0x20000) for start in range(0, 0x400000, 0x20000)]
SECTOR = 0x1000
MARK = b"Tonnenticker: erase everything"

ADDRESS = {"street": "Am Markt", "houseNumber": "21", "zip": "28195", "city": "Bremen", "country": "DE"}
API_KEY, HOTSPOT = "test-key-reset", "test-hotspot"
HOLD = "Zum Löschen drei Sekunden halten"
# After the button has been held long enough. The board starts again and erases
# everything within the first second.
CUTS = (0.05, 0.78, 0.82, 0.86, 0.9)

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
        board.save("address", json.dumps(ADDRESS, separators=(",", ":")))
        # Made up, because the firmware itself contains the real ones
        board.save("time_zone", "TST-2TDT,M3.5.0/3,M10.5.0/4")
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
        time.sleep(3.05)

    def stop_chip(self):
        """Pulls the reset line at once, like a power cut, and leaves the chip in its boot loader."""
        UnixTightReset(self.port)()  # switches both lines at once, otherwise the firmware starts
        time.sleep(0.1)

    def read_flash(self, *areas):
        """Returns the content of each area. The firmware does not run in between."""
        with tempfile.TemporaryDirectory() as directory:
            return [self._read_area(Path(directory) / "area", *area) for area in areas]

    def _read_area(self, path, offset, size):
        for baud in (230400, 230400, 230400, 115200, 115200):  # 460800 fails too often
            command = [sys.executable, "-m", "esptool", "--chip", "esp32", "--port", self.port.port]
            command += ["--baud", str(baud), "--before", "no-reset", "--after", "no-reset"]
            command += ["read-flash", hex(offset), hex(size), str(path)]
            self.stop_chip()
            self.port.close()
            try:
                result = subprocess.run(command, capture_output=True, text=True, timeout=300)
                if result.returncode == 0:
                    return path.read_bytes()  # esptool has compared the checksum
                reason = board_tool.MAC_ADDRESS.sub("(hidden)", result.stdout + result.stderr)
                done(f"reading at {baud} baud failed: {reason.partition('fatal error')[2][:200]!r}")
            finally:
                self.port.open()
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
    wait_for_secret(tester, ssid)
    tester.tap(ssid, "the network")
    tester.enter_password("test-xxxxx")
    result = tester.wait_for("Falsches Passwort", "Nicht erreichbar", "Keine Verbindung", seconds=40)
    expect(result == "Falsches Passwort", "Wrong explanation for a wrong password.")
    tester.tap("Anderes WLAN")
    tester.wait_for("WLAN wählen")
    tester.tap(BACK)
    tester.assert_dates()
    board.wait_until_online(40)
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
    done(f"router lost, set up again without a restart, free memory {board.info()['low_free']}")
    tester.restart()
    tester.assert_dates()
    board.wait_until_online()
    done("still there after a restart")


def assert_erased(tester, areas):
    """Lets the board finish and searches what is left once it shows the first page."""
    tester.wait_for("Deutsch", seconds=10)
    tester.board.release()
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
        point = tester.board.locate("Auf Werkseinstellungen zurücksetzen")
        for _ in range(4):
            tester.board.tap(*point)
        tester.wait_for("Alles entfernen")
        point = tester.board.locate(HOLD)
        for _ in range(4):
            tester.board.tap(*point)
        tester.tap("Abbrechen")
        tester.tap(BACK)
        tester.assert_dates()
    done("taps alone do nothing")

    tester.hold_reset_button()
    since = time.monotonic()
    tester.wait_for("Deutsch", seconds=10)
    done(f"reset, first page after {time.monotonic() - since:.1f} s")
    time.sleep(1)
    expect(tester.sees("English"), "The finger still on the display has chosen a language.")
    assert_erased(tester, areas)
    done("nothing found in the flash afterwards")


def cut_power(tester):
    interrupted = 0
    for cut in CUTS:
        tester.fill()
        tester.hold_reset_button()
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
    with board_tool.open_port(board_tool.find_port()) as port:
        tester = Tester(port, ssid, password)
        failed = True
        try:
            if "--power-cuts" in sys.argv:
                cut_power(tester)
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
            for key in ("address", "time_zone", "api_key", "hotspot", "fetch", "response", "done", "today"):
                tester.board.save(key)
            tester.board.release()
            tester.board.save("language", "de")
            tester.board.set_wifi(ssid, password)
            tester.restart()
            tester.board.wait_until_online()
        sys.exit(failed)


if __name__ == "__main__":
    main()
