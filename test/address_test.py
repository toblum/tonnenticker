"""Enters an address on a board running the developer version by touch alone, up to the dates.

  python3 test/address_test.py [PICTURE_DIRECTORY]

Needs stored WiFi credentials (see board.py wifi) and the internet. Uses the real services: the
street directory and one request to binable, for the town hall in Bremen. Forgets the address
stored on the board before and afterwards.
"""

import sys
import time
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(ROOT / "scripts"))

import board as board_tool  # noqa: E402
from setup_test import BACK, BACKSPACE, SetupFailed, User  # noqa: E402

SETUP = ("address", "time_zone", "fetch", "response", "done", "today")


def forget_address(user):
    for key in SETUP:
        user.board.save(key)
    user.restart()
    user.board.request("watch-memory")


def run(user, pictures):
    board = user.board
    started = time.monotonic()

    def done(what):
        info = board.info()
        print(f"{time.monotonic() - started:5.1f} s  {what}, memory: {info['free']} free, "
              f"{info['low_free']} at worst, largest block {info['low_block']} at worst",
              flush=True)
        board.request("watch-memory")

    def picture(name):
        if pictures:
            (pictures / f"board-{name}.png").write_bytes(board_tool.png(board.screenshot()))

    board.save("language", "de")
    forget_address(user)
    user.wait_for("Land wählen")
    done("countries")

    # Without the internet everything can be typed.
    board.wait_until_online()
    board.simulate_outage(True)
    user.tap("Deutschland")
    user.type("28195")
    user.wait_for("Suche nicht erreichbar. Ort:", seconds=12)
    done("no lookup without the internet")

    board.simulate_outage(False)
    board.wait_until_online()
    user.tap(BACK)
    user.tap(BACKSPACE)
    user.type("5")
    since = time.monotonic()
    user.wait_for("Straße in 28195 Bremen", seconds=12)
    done(f"place found after {time.monotonic() - since:.1f} s")
    user.type("am m")
    since = time.monotonic()
    user.wait_for("Am Markt", seconds=12)
    done(f"street found {time.monotonic() - since:.1f} s after typing")
    picture("street")
    user.tap("Am Markt")
    user.wait_for("Hausnummer, Am Markt")
    user.type("21")
    picture("house-number")

    board.simulate_outage(True)
    user.tap("Prüfen")
    user.wait_for("Kein Internet", seconds=60)
    done("failure explained")
    picture("no-internet")
    board.simulate_outage(False)
    board.wait_until_online()
    user.tap("Nochmal")
    since = time.monotonic()
    # Names of bins there, whichever comes next
    user.wait_for("Restmüll", "Papier", "Bio", "Wertstoff", "Weihnachtsbaum", seconds=60)
    done(f"dates after {time.monotonic() - since:.1f} s")
    picture("dates")
    user.restart()
    board.request("watch-memory")
    user.wait_for("Restmüll", "Papier", "Bio", "Wertstoff", "Weihnachtsbaum")
    done("dates still there after a restart")


def main():
    pictures = Path(sys.argv[1]) if len(sys.argv) > 1 else None
    if pictures:
        pictures.mkdir(parents=True, exist_ok=True)
    with board_tool.open_port(board_tool.find_port()) as port:
        user = User(port)
        try:
            run(user, pictures)
        except (SetupFailed, board_tool.BoardError) as error:
            print(f"Failed: {error}", flush=True)
            sys.exit(1)
        finally:
            user.board.release()
            forget_address(user)  # also ends a simulated outage


if __name__ == "__main__":
    main()
