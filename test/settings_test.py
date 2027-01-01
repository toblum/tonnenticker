"""Tests the settings page in the network at home on a board running the developer version, and
measures the memory.

  python3 test/settings_test.py SSID_FILE PASSWORD_FILE

This computer plays the browser, and instead of binable it answers the board, encrypted and with a
recorded answer. Names, addresses, passwords and PINs never appear in the output. Ends with a working
connection and without an address.
"""

import base64
import contextlib
import http.client
import json
import socket
import struct
import sys
import threading
import time
import traceback
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(ROOT / "scripts"))

import board as board_tool  # noqa: E402
from network_test import MEMORY_RESERVE, RESPONSE, StandIn  # noqa: E402
from phone_test import ADDRESS, MOST_CONNECTIONS, SlowPhone, UsbPhone, expect  # noqa: E402
from setup_test import BACK, SetupFailed, User  # noqa: E402

NAME = "tonnenticker.local"
CHECKS_WITH_SLOW_BROWSERS = 20
CHECKS_WITH_SETTINGS_OPEN = 20
CHECKS_THAT_WAIT = 3
MOST_WAITING = 2  # as in web_server.cpp
REMINDER = 1799164800  # 5 January 2027, 17:00 in Bremen: paper and recyclables tomorrow
KEPT = ("address", "api_key", "fetch", "response", "done", "today", "hotspot", "settings",
        "local_number")
PURPLE = 0xF81F  # #ff00ff in RGB565


class Browser:
    """At home, with a new connection for each request."""

    def __init__(self, address, host=NAME):
        self.address, self.host = address, host
        self.token = ""
        self.heard = b""  # everything the board has ever said

    def ask(self, path, data=None, host=None, origin=None):
        headers = {"Host": host or self.host}
        if self.token:
            headers["Authorization"] = f"Bearer {self.token}"
        body = None
        if data is not None:
            headers |= {"Origin": origin or f"http://{self.host}", "Content-Type": "application/json"}
            body = json.dumps(data).encode()
        connection = http.client.HTTPConnection(self.address, timeout=8)
        with contextlib.closing(connection):
            connection.request("GET" if data is None else "POST", path, body, headers)
            response = connection.getresponse()
            answer = response.read()
        self.heard += answer
        return response.status, answer

    def json(self, path, data=None):
        status, answer = self.ask(path, data)
        expect(status == 200, f"{path} answers {status}.")
        return json.loads(answer)

    def follow(self, state):
        """Waits for the result of a check. Returns the state then."""
        expect("problem" not in state, f"Refused: {state.get('problem')}")
        deadline = time.monotonic() + 25
        while state["checking"]:
            expect(time.monotonic() < deadline, "The check does not end.")
            time.sleep(0.2)
            state = self.json("/state")
        return state


def ask_for_name(address, name):
    """Returns what the name service of the board says about it, or None."""
    host = name.removesuffix(".local").encode()
    question = b"\x12\x34\0\0\0\1\0\0\0\0\0\0" + bytes([len(host)]) + host + b"\5local\0\0\1\0\1"
    with socket.socket(socket.AF_INET, socket.SOCK_DGRAM) as client:
        client.settimeout(0.7)
        for _ in range(4):
            client.sendto(question, (address, 5353))
            with contextlib.suppress(TimeoutError):
                answer = client.recv(1500)
                # The record after the question: two bytes of time to live, the length, the address
                at = answer.index(b"\0\1\0\1", len(question))
                return socket.inet_ntoa(answer[at + 10 : at + 14])
    return None


def new_pin(user):
    if user.board.request("pin"):
        user.tap(BACK)
        time.sleep(0.4)
    user.board.tap(160, 60)
    deadline = time.monotonic() + 4
    while time.monotonic() < deadline:
        if pin := user.board.request("pin"):
            return pin
    raise SetupFailed("No PIN at the display.")


def log_in(user, browser):
    answer = browser.json("/login", {"pin": new_pin(user), "language": "de"})
    expect("token" in answer, "The PIN is refused.")
    browser.token = answer["token"]


def colored(board, color):
    pixels = board.screenshot()
    return sum(1 for (pixel,) in struct.iter_unpack("<H", pixels) if pixel == color)


def brightest(board, seconds=4):
    """The three colours of the LED at their brightest during this time."""
    deadline = time.monotonic() + seconds
    most = [0, 0, 0]
    while time.monotonic() < deadline:
        most = [max(pair) for pair in zip(most, map(int, board.info()["led"].split(",")))]
    return most


def set_up(user, server, ssid, password):
    """Up to the dates at the display. This computer cannot join the hotspot, so over USB."""
    board = user.board
    for key in KEPT:
        board.save(key)
    board.save("language", "de")
    board.set_wifi(ssid, password)
    user.restart()
    board.wait_until_online()
    trust(board, server)
    board.request("watch-memory")
    user.wait_for("Per Handy einrichten", "Land wählen", seconds=20)
    if user.sees("Land wählen"):
        user.tap(BACK)
        user.wait_for("Per Handy einrichten")
    user.tap("Per Handy einrichten")
    user.wait_for("http://4.3.2.1", "WLAN behalten", seconds=10)
    board.request("serve-inside")
    phone = UsbPhone(board)
    if phone.ask("/state")["step"] == "wifi":
        phone.ask("/keep-wifi", {})


def trust(board, server):
    board.trust(server.root_bundle)
    board.request("stand-in " + base64.b64encode(server.url.encode()).decode())


def run(user, ssid, password, server, start_server):
    board = user.board
    started = time.monotonic()

    def done(what):
        info = board.info()
        print(f"{time.monotonic() - started:5.1f} s  {what}, memory: {info['free']} free, "
              f"{info['low_free']} at worst, largest block {info['low_block']} at worst", flush=True)
        board.request("watch-memory")
        return int(info["low_free"])

    set_up(user, server, ssid, password)
    address = start_server()
    phone = UsbPhone(board)
    expect(phone.ask("/address", ADDRESS).get("accepted"), "The address is refused.")
    phone.wait(lambda state: state["step"] == "finished", "the dates")
    with contextlib.suppress(SetupFailed, board_tool.BoardError):
        phone.ask("/finished", {})
    time.sleep(4)
    expect(board.info()["hotspot"] == "0", "The hotspot is still open.")
    done("set up")

    # --- To be found, but closed ---
    expect(ask_for_name(address, NAME) == address, "The name does not lead to the board.")
    expect(ask_for_name(address, "tonnenticker-2.local") is None, "Answers for another name.")
    browser = Browser(address)
    page = browser.ask("/")
    expect(page[0] == 200 and Browser(address, address).ask("/")[0] == 200, "The page is missing.")
    expect(browser.ask("/", host="example.com")[0] == 403, "Any name is good enough.")
    for path in ("/settings", "/state", "/countries", "/places", "/streets"):
        expect(browser.ask(path) == (401, b""), f"{path} can be read without a login.")
    for path in ("/settings", "/address", "/api-key", "/save-anyway"):
        expect(browser.ask(path, {"language": "en"}) == (401, b""), f"{path} works without a login.")
    done("found by its name, nothing to read without the PIN")

    pin = new_pin(user)
    expect(user.sees(f"http://{NAME}") and user.sees(f"http://{address}"), "No address at the display.")
    wrong = "000000" if pin != "000000" else "000001"
    expect("2 Sekunden" in browser.json("/login", {"pin": wrong})["problem"], "No wait.")
    expect("token" not in browser.json("/login", {"pin": pin}), "No need to wait.")
    time.sleep(2.1)
    expect("4 Sekunden" in browser.json("/login", {"pin": wrong})["problem"], "No longer wait.")
    log_in(user, browser)  # another PIN, so the owner need not wait
    expect(not board.request("pin"), "The PIN is still at the display.")
    expect(browser.ask("/settings", {"language": "en"}, origin="http://example.com")[0] == 403,
           "A foreign page can change something.")
    expect(browser.json("/settings")["language"] == "de", "A foreign page has changed something.")
    done("logged in")

    # --- Changes ---
    board.set_time(REMINDER)
    user.wait_for("Heute rausstellen")
    expect(colored(board, PURPLE) == 0, "Purple from the start.")
    since = time.monotonic()
    answer = browser.json("/settings", {"color_5": "#ff00ff", "hidden_6": "1", "led_brightness": "40"})
    expect("problem" not in answer, "The change is refused.")
    while user.sees("Wertstoff"):
        expect(time.monotonic() - since < 3, "The display does not change.")
    print(f"Changed at the display after {time.monotonic() - since:.1f} s")

    def check_changes():
        time.sleep(0.5)
        expect(user.sees("Papier") and not user.sees("Wertstoff"), "The hidden bin is shown.")
        expect(colored(board, PURPLE) > 1000, "The colour is wrong.")
        red, green, blue = brightest(board)
        expect(85 <= red <= 110 and green == 0 and 60 <= blue <= 110, f"LED: {red} {green} {blue}")

    check_changes()
    done("colour, hidden bin and LED changed at once")

    before = board.screenshot()
    answer = browser.json("/settings", {"auto_brightness": "0", "brightness": "20", "rotated": "1"})
    expect("problem" not in answer, "The display settings are refused.")
    time.sleep(1.5)
    expect(board.info()["backlight"] == "51", "The brightness does not change.")
    pixels = [pixel for (pixel,) in struct.iter_unpack("<H", before)]
    expect(struct.pack(f"<{len(pixels)}H", *reversed(pixels)) == board.screenshot(), "Not upside down.")
    browser.json("/settings", {"auto_brightness": "1", "rotated": "0"})
    time.sleep(1.5)
    expect(before == board.screenshot(), "Not upright again.")
    done("brightness and rotation changed at once")
    user.restart()
    board.wait_until_online()
    start_server()
    trust(board, server)
    board.request("watch-memory")
    board.set_time(REMINDER)
    user.wait_for("Heute rausstellen")
    check_changes()
    expect(browser.ask("/settings")[0] == 401, "The login survives a restart.")
    log_in(user, browser)
    browser.json("/settings", {"language": "en"})
    user.wait_for("Put out today")
    browser.json("/settings", {"language": "de"})
    browser.json("/settings", {"reminder_start": "23:00", "hidden_6": "0"})
    user.wait_for("Morgen")
    time.sleep(0.3)
    expect(board.info()["led"] == "0,0,0", "The LED still reminds.")
    done("all there after a restart, language and times changed")

    # --- API key ---
    board.set_time(int(time.time()))  # the certificate of the stand-in is only valid for some days
    time.sleep(3)
    key = "example-" + "key"
    server.status = 401
    state = browser.follow(browser.json("/api-key", {"key": key}))
    title = state.get("failure", {}).get("title")
    expect(title == "API-Key falsch", f"A wrong key is not reported, but: {title}")
    expect(server.authorizations[-1] == f"ApiKey {key}", "The key has not been tried.")
    expect(browser.json("/settings")["api_key"] is False, "A wrong key is stored.")
    server.status = 200
    expect("failure" not in browser.follow(browser.json("/api-key", {"key": key})), "The key is refused.")
    expect(browser.json("/settings")["api_key"] is True, "The key is not stored.")
    server.status = 401
    browser.follow(browser.json("/api-key", {"key": key + "-2"}))
    server.status = 400
    failure = browser.follow(browser.json("/address", ADDRESS | {"house_number": "999"}))["failure"]
    expect(failure["title"] == "Adresse unbekannt", "An unknown address is not reported.")
    expect(server.authorizations[-1] == f"ApiKey {key}", "The refused key has replaced the good one.")
    expect(browser.json("/settings")["address"]["house_number"] == ADDRESS["house_number"], "Address lost.")
    server.status = 200
    done("API key and address checked")

    lowest = crowd(user, server, browser, address, done)
    for secret in (password, ssid, key.encode()):
        expect(secret not in browser.heard, "An answer contains a secret.")
    print(f"Least free memory: {lowest} bytes")
    expect(lowest >= MEMORY_RESERVE, "Not enough memory.")


def crowd(user, server, browser, address, done):
    """Slow browsers while the board checks an address that brings new dates. They send 20 requests
    ahead, which real ones never do. Who wants a long answer has to wait for the end of the check, but
    two others still get short ones: in every second round the page, which asks for the result and saves a
    change, otherwise slow browsers that do the same, too. A change would close the list of settings at the
    display, so nobody saves anything while that is measured."""
    board = user.board
    sizes = {target: len(browser.ask(target)[1])
             for target in ("/", "/settings", "/countries", "/texts/de", "/state")}
    print(f"Sizes of the answers: {sizes}")
    del sizes["/"]  # comes straight from the flash
    largest = max(sizes, key=sizes.get)
    authorization = f"Authorization: Bearer {browser.token}\r\n"

    change = {"led_brightness": "40"}  # as it is

    def slow_browser(target=largest, data=None):
        return SlowPhone(address, target, 80, NAME, authorization, data)

    def idle_memory():
        time.sleep(3)
        return int(board.info()["free"])

    def wait_until(condition, what, seconds=9):
        deadline = time.monotonic() + seconds
        while not condition():
            expect(time.monotonic() < deadline, what)

    def start_check():
        expect("problem" not in browser.json("/address", ADDRESS), "The address is refused.")

    def end_check():
        state = browser.follow(browser.json("/state"))
        expect("failure" not in state, "The dates did not arrive.")

    idle = idle_memory()
    lowest = []
    for i in range(CHECKS_WITH_SLOW_BROWSERS + CHECKS_WITH_SETTINGS_OPEN):
        settings_open = i >= CHECKS_WITH_SLOW_BROWSERS
        if settings_open and not board.request("pin"):
            new_pin(user)
        server.gate = threading.Event()
        connections, count = server.connections, len(server.requests)
        start_check()
        wait_until(lambda: server.connections > connections, "The check does not start.")
        wait_until(lambda: board.info()["phones"] == "0", "The page is still connected.")
        waiting = [slow_browser() for _ in range(MOST_WAITING)]
        wait_until(lambda: board.info()["phones"] == str(MOST_WAITING), "The browsers do not get in.")
        others = [slow_browser("/state"),
                  slow_browser("/state") if settings_open else slow_browser("/settings", change)] if i % 2 else []

        def look():
            for one in (*waiting, *others):
                one.sip()

        wait_until(lambda: look() or all(one.received for one in others), "No short answers.")
        for _ in range(0 if others else 3):
            since = time.monotonic()
            expect(browser.json("/state")["checking"], "The check is over.")
            expect(time.monotonic() - since < 2, "The page has to wait for its short answer.")
            look()
        expect(not any(one.received for one in waiting), "A long answer during the check.")
        board.request("watch-memory")
        board.request("redraw")
        server.gate.set()
        if not others and not settings_open:  # the encryption begins right now
            expect(browser.json("/settings", change) == {}, "The answer to a change is long.")
        wait_until(lambda: look() or len(server.requests) > count, "No request for the dates.", 15)
        if not others and not settings_open:
            expect(browser.json("/settings", change) == {}, "The answer to a change is long.")
        after = time.monotonic() + 1  # reads the dates and shows them
        while time.monotonic() < after:
            look()
        wait_until(lambda: look() or all(one.received for one in waiting), "No answers after the check.")
        expect(all(one.connected for one in waiting), "The browsers were done too early.")
        expect(bool(board.request("pin")) == settings_open, "The wrong screen has been measured.")
        lowest.append(done(f"check {i + 1}, {len(waiting)} slow browsers waiting, {len(others)} others"
                           + (", settings open" if settings_open else "")))
        for one in (*waiting, *others):
            one.socket.close()
        end_check()

    # The other way round: a slow browser is getting its answers when the check starts, which has to wait
    # until at most the rest of one is on its way, but not for ever.
    for _ in range(CHECKS_THAT_WAIT):
        slow = slow_browser()
        wait_until(lambda: slow.sip() or board.info()["answering"] == "1", "No answer for the slow browser.")
        connections = server.connections
        server.gate = None
        board.request("watch-memory")
        start_check()
        since = time.monotonic()
        wait_until(lambda: slow.sip() or server.connections > connections, "The check never starts.", 15)
        waited = time.monotonic() - since
        end_check()
        lowest.append(done(f"check during an answer, started after {waited:.1f} s"))
        slow.socket.close()

    lost = idle - idle_memory()
    # The network stack remembers closed connections for two minutes, up to 16 with 200 bytes each. After
    # that it is back.
    print(f"Less free memory afterwards: {lost} bytes")
    expect(lost < 5000, "Memory gets lost.")
    crowded = lowest[:-CHECKS_THAT_WAIT]
    for name, part in (("main screen", crowded[:CHECKS_WITH_SLOW_BROWSERS]),
                       ("settings open", crowded[CHECKS_WITH_SLOW_BROWSERS:]),
                       ("only the page besides", crowded[::2]), ("slow ones besides", crowded[1::2])):
        print(f"With slow browsers, {name}: {min(part)} bytes, median {sorted(part)[len(part) // 2]}, "
              f"{len(part)} checks")
    return min(lowest)


def main():
    ssid, password = (Path(name).read_bytes().rstrip(b"\r\n") for name in sys.argv[1:3])
    with open(RESPONSE, "rb") as file:
        server = StandIn(file.read())
    stop_server = lambda: None  # noqa: E731

    with board_tool.open_port(board_tool.find_port()) as port:
        user = User(port)

        def start_server():
            """Again after each restart of the board, which leaves the old connection dead."""
            nonlocal stop_server
            stop_server()
            address = user.board.request("relay")
            stop = threading.Event()
            thread = threading.Thread(target=server.serve, args=(address, stop))
            thread.start()

            def stop_server():
                stop.set()
                thread.join()

            return address

        failed = False
        try:
            run(user, ssid, password, server, start_server)
        except (SetupFailed, board_tool.BoardError, OSError, http.client.HTTPException) as error:
            line = traceback.extract_tb(error.__traceback__)[1].lineno
            # The message of an OSError may contain the address.
            what = f"{type(error).__name__} {error.errno}" if isinstance(error, OSError) else error
            print(f"Failed: {what} (line {line})", flush=True)
            failed = True
        stop_server()
        for key in KEPT:
            user.board.save(key)
        user.board.set_wifi(ssid, password)
        user.restart()
        sys.exit(failed)


if __name__ == "__main__":
    main()
