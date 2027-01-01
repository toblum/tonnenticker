"""Sets up a board running the developer version by touch alone, like a user would.

  python3 test/setup_test.py SSID_FILE PASSWORD_FILE

Needs a network in reach. Name and password never appear in the output, nor does this take
pictures. Starts with a new device and ends with a working connection, also if something fails.
"""

import contextlib
import sys
import time
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(ROOT / "scripts"))

import board as board_tool  # noqa: E402

# See icons.h
SHIFT, BACKSPACE, BACK = "\uf062", "\uf55a", "\uf060"
MISSING = "Test Netz (gibt's nicht)"


class SetupFailed(Exception):
    """Never contains anything secret."""


class User:
    """Use it in a `with` statement: until the end of it, the board reports where fingers touch."""

    def __init__(self, port):
        self.port = port
        self.board = board_tool.Board(port)

    def __enter__(self):
        return self

    def __exit__(self, *_):
        """Also after an error or Ctrl+C. Whoever reads the reports could tell a typed password."""
        if self._stop_reports():
            return
        with contextlib.suppress(OSError):  # a serial error, too
            board_tool.reset(self.port)  # it never reports after a start
        if not self._stop_reports():
            print("Warning: The board may still report where fingers touch. Unplug it and plug it in again.",
                  flush=True)

    def _stop_reports(self):
        """Never raises a problem with the board, that would hide the one that ended the test."""
        try:
            self.board.request("touch-test 0")
        except (board_tool.BoardError, OSError):
            return False
        return True

    def restart(self):
        board_tool.reset(self.port)
        time.sleep(0.5)
        self.board.info()  # answers once the app runs
        self.board.request("touch-test 1")  # reports real fingers, see Board
        time.sleep(0.3)

    def sees(self, text):
        return self.board.locate(text) is not None

    def wait_for(self, *texts, seconds=5):
        """Returns the first of these texts to appear."""
        deadline = time.monotonic() + seconds
        while time.monotonic() < deadline:
            for text in texts:
                if self.sees(text):
                    return text
            time.sleep(0.1)
        raise SetupFailed("Did not appear: " + " / ".join(texts))

    def tap(self, text, name=None):
        """`name` describes a text that is secret."""
        for _ in range(8):
            point = self.board.locate(text)
            if not point:
                raise SetupFailed(f"Nothing to tap: {name or text}")
            if point[1] < 225:
                self.board.touch(*point)
                time.sleep(0.06)
                self.board.release()
                time.sleep(0.06)
                return
            for y in range(220, 60, -20):  # further down in the list
                self.board.touch(160, y)
            self.board.release()
            time.sleep(1)
        raise SetupFailed(f"Out of reach: {name or text}")

    def type(self, text):
        for character in text:
            self._type_character(character)

    def _type_character(self, character):
        # The key that leads to each page, starting with the page shown.
        for page in ("", "abc", "123", "#=<", "abc", "äöé", "1/3", "2/3"):
            if page and not self.sees(page):
                continue
            if page:
                self.tap(page)
            for _ in range(3):  # off, once, locked
                if self.sees(character) or not self.sees(SHIFT):
                    break
                self.tap(SHIFT)
            if self.sees(character):
                self.tap(character, "a character")
                return
        raise SetupFailed("A character is not on the keyboard.")

    def enter_password(self, password):
        self.type(password)
        time.sleep(1.7)  # the last character stays readable for a moment
        if not self.sees("*" * len(password)):
            differences = [n for n in range(-3, 4) if self.sees("*" * (len(password) + n))]
            info = self.board.info()
            raise SetupFailed(f"The field does not hold as many characters as typed. Difference: {differences}, "
                              f"longest pause {info['pause_ms']} ms, repeated requests {self.board.repeats}")
        self.tap("Verbinden")


def run(user, ssid, password):
    board = user.board
    started = time.monotonic()

    def done(what):
        print(f"{time.monotonic() - started:5.1f} s  {what}", flush=True)

    def result(*texts):
        since = time.monotonic()
        text = user.wait_for(*texts, seconds=40)
        done(f"{text}, after {time.monotonic() - since:.1f} s")
        return text

    for key in ("address", "fetch", "response", "done", "today", "language"):
        board.save(key)
    board.request("forget-wifi")
    user.restart()
    user.wait_for("Deutsch")
    user.tap("Deutsch")
    user.wait_for("WLAN wählen")
    user.restart()
    user.wait_for("WLAN wählen")
    done("language chosen, still known after a restart")

    wait_for_secret(user, ssid)
    done("network found, free memory " + board.info()["free"])

    user.tap(ssid, "the network")
    wrong = "test-" + "x" * 5
    user.enter_password(wrong)
    if result("Falsches Passwort", "Nicht erreichbar", "Keine Verbindung") != "Falsches Passwort":
        raise SetupFailed("Wrong explanation for a wrong password.")
    user.tap("Passwort ändern")
    for _ in wrong:
        user.tap(BACKSPACE)

    user.enter_password(password)
    done(f"password typed, free memory {board.info()['free']}")
    if result("Land wählen", "Falsches Passwort", "Nicht erreichbar",
              "Keine Verbindung") != "Land wählen":
        raise SetupFailed("No connection with the right password.")
    user.restart()
    result("Land wählen")

    user.tap(BACK)
    user.wait_for("Anderes WLAN eintragen")
    time.sleep(5)  # the list is there
    user.tap("Anderes WLAN eintragen")
    user.type(MISSING)
    user.tap("Weiter")
    user.enter_password(wrong)
    if result("Falsches Passwort", "Nicht erreichbar", "Keine Verbindung") != "Nicht erreichbar":
        raise SetupFailed("Wrong explanation for a missing network.")
    user.tap("Anderes WLAN")
    user.wait_for("WLAN wählen")
    user.tap(BACK)
    result("Land wählen")
    print("Shortest free memory block:", board.info()["block"])


def wait_for_secret(user, text):
    for _ in range(100):
        time.sleep(0.15)
        if user.sees(text):
            return
    raise SetupFailed("The network is not in the list.")


def main():
    ssid, password = (Path(name).read_bytes().rstrip(b"\r\n") for name in sys.argv[1:3])
    with board_tool.open_port(board_tool.find_port()) as port, User(port) as user:
        try:
            run(user, ssid.decode(), password.decode())
        except (SetupFailed, board_tool.BoardError) as error:
            print(f"Failed: {error}", flush=True)
            user.board.release()
            user.board.save("language", "de")
            user.board.set_wifi(ssid, password)
            sys.exit(1)


if __name__ == "__main__":
    main()
