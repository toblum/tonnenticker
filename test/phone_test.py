"""Sets up a board running the developer version with the page for phones, and measures the memory.

  python3 test/phone_test.py SSID_FILE PASSWORD_FILE [--serve]

This computer cannot join the hotspot. So the board takes the requests for the network and its
password over USB, and later opens the same servers in the home network, too, for as much load as
phones can cause. Instead of binable and OpenPLZ this computer answers, encrypted and with recorded
answers. Name and password never appear in the output. Ends with a working connection and without an
address. With --serve it stops at the address, for a look at the page with a browser.
"""

import base64
import contextlib
import http.client
import json
import socket
import sys
import threading
import time
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(ROOT / "scripts"))

import board as board_tool  # noqa: E402
from network_test import MEMORY_RESERVE, RESPONSE, StandIn  # noqa: E402
from setup_test import SetupFailed, User  # noqa: E402

HOST = "4.3.2.1"
WEB_PORT, DNS_PORT = 8080, 8053
CHECKS_WHILE_RELOADING = 4
CHECKS_WITH_SLOW_PHONES = 10
MOST_CONNECTIONS = 2  # as in web_server.cpp
ADDRESS = {"country": "DE", "zip": "28195", "city": "Bremen", "street": "Am Markt", "house_number": "21"}
BINS = ("Restmüll", "Papier", "Bio", "Wertstoff", "Weihnachtsbaum")


def expect(condition, what):
    if not condition:
        raise SetupFailed(what)


class UsbPhone:
    """Asks the web server of the hotspot over USB. Works without any network."""

    def __init__(self, board):
        self.board = board

    def ask(self, path, data=None):
        head = f"{'GET' if data is None else 'POST'} {path} HTTP/1.1\r\nHost: {HOST}\r\n"
        body = b""
        if data is not None:
            body = json.dumps(data, ensure_ascii=False).encode()
            head += f"Origin: http://{HOST}\r\nContent-Type: application/json\r\n"
            head += f"Content-Length: {len(body)}\r\n"
        self.board.request("phone-ask " + base64.b64encode(head.encode() + b"\r\n" + body).decode())
        answer = b""
        deadline = time.monotonic() + 5
        while time.monotonic() < deadline:
            answer += base64.b64decode(self.board.request("phone-answer"))
            head, _, body = answer.partition(b"\r\n\r\n")
            length = head.partition(b"Content-Length: ")[2].partition(b"\r\n")[0]
            if length and len(body) == int(length):
                expect(b" 200 " in head, "The board refused a request.")
                return json.loads(body)
        raise SetupFailed("The web server does not answer.")

    def wait(self, condition, what, seconds=45):
        deadline = time.monotonic() + seconds
        while time.monotonic() < deadline:
            state = self.ask("/state")
            if condition(state):
                return state
            time.sleep(0.3)
        raise SetupFailed(f"Did not happen: {what}")


class Phone:
    """The same through the home network, with a connection that stays open like a browser's."""

    def __init__(self, address):
        self.connection = http.client.HTTPConnection(address, WEB_PORT, timeout=8)

    def ask(self, path, data=None, host=HOST):
        headers = {"Host": host, "User-Agent": "Test " + "x" * 200}
        if data is not None:
            headers |= {"Origin": f"http://{HOST}", "Content-Type": "application/json"}
        body = None if data is None else json.dumps(data, ensure_ascii=False).encode()
        self.connection.request("GET" if data is None else "POST", path, body, headers)
        response = self.connection.getresponse()
        return response, response.read()

    def json(self, path, data=None):
        return json.loads(self.ask(path, data)[1])


class Reloading:
    """Somebody who keeps reloading the page."""

    def __init__(self, address):
        self.address = address
        self.files = self.errors = 0
        self.stop = threading.Event()
        self.thread = threading.Thread(target=self._run)

    def __enter__(self):
        self.thread.start()
        return self

    def __exit__(self, *_):
        self.stop.set()
        self.thread.join()

    def _run(self):
        phone = Phone(self.address)
        while not self.stop.is_set():
            try:
                for path in ("/", "/texts", "/countries"):
                    response, body = phone.ask(path)
                    self.files += response.status == 200 and len(body) == int(response.headers["Content-Length"])
            except (OSError, http.client.HTTPException, ValueError):
                self.errors += 1
                phone.connection.close()
            time.sleep(0.1)


class SlowPhone:
    """Asks for the largest answer again and again but takes little at a time, so that the answers pile
    up on the board. With `data` it sends that as the page would."""

    def __init__(self, address, target, port=WEB_PORT, host=HOST, more="", data=None):
        body = "" if data is None else json.dumps(data)
        if body:
            more += (f"Origin: http://{host}\r\nContent-Type: application/json\r\n"
                     f"Content-Length: {len(body)}\r\n")
        self.request = (f"{'POST' if body else 'GET'} {target} HTTP/1.1\r\nHost: {host}\r\n{more}\r\n"
                        f"{body}").encode()
        self.socket = socket.socket()
        self.socket.setsockopt(socket.SOL_SOCKET, socket.SO_RCVBUF, 1)  # the least possible
        self.socket.settimeout(8)
        self.socket.connect((address, port))
        self.socket.sendall(self.request * 20)
        self.received = 0
        self.connected = True

    def sip(self):
        self.socket.settimeout(0.01)
        try:
            data = self.socket.recv(100)
            self.received += len(data)
            self.connected = bool(data)
        except TimeoutError:
            pass
        except OSError:
            self.connected = False


def run(user, ssid, password, serve):
    board = user.board
    started = time.monotonic()

    def done(what):
        info = board.info()
        print(f"{time.monotonic() - started:5.1f} s  {what}, memory: {info['free']} free, "
              f"{info['low_free']} at worst, largest block {info['low_block']} at worst", flush=True)
        board.request("watch-memory")
        return int(info["low_free"])

    for key in ("address", "fetch", "response", "done", "today", "hotspot"):
        board.save(key)
    board.save("language", "de")
    board.request("forget-wifi")
    user.restart()
    board.request("watch-memory")
    user.wait_for("Per Handy einrichten")
    user.tap("Per Handy einrichten")
    user.wait_for(f"http://{HOST}")
    expect(board.info()["hotspot"] == "1", "The servers of the hotspot do not run.")
    board.request("serve-inside")
    phone = UsbPhone(board)

    def reachable(state):
        return not state["scanning"] and any(network["ssid"] == ssid for network in state["networks"])

    if not reachable(phone.wait(lambda state: not state["scanning"], "the search")):
        phone.ask("/scan", {})
        phone.wait(reachable, "the network in the list")
    done("hotspot open, networks listed")

    phone.ask("/connect", {"ssid": ssid, "password": "test-wrong"})
    user.wait_for("Verbinde")
    phone.wait(lambda state: "failure" in state, "an explanation for a wrong password")
    user.wait_for("Falsches Passwort")
    done("wrong password explained")
    since = time.monotonic()
    expect("problem" not in phone.ask("/connect", {"ssid": ssid, "password": password}), "Refused.")
    phone.wait(lambda state: state["step"] == "address", "the connection")
    user.wait_for("Schritt 2 von 2: Adresse")
    done(f"connected after {time.monotonic() - since:.1f} s")
    board.wait_until_online()

    with open(RESPONSE, "rb") as file:
        server = StandIn(file.read())
    address = board.request("relay")
    board.request("serve-at-home")
    board.trust(server.root_bundle)
    board.request("stand-in " + base64.b64encode(server.url.encode()).decode())
    stop = threading.Event()
    serving = threading.Thread(target=server.serve, args=(address, stop))
    serving.start()
    try:
        if serve:
            Path(ROOT / ".pio/board_address.txt").write_text(address)  # not for the log
            print(f"Page for a browser at port {WEB_PORT} of the board. Enter ends this.", flush=True)
            sys.stdin.readline()
            return
        check_servers(address)
        done("web and name server only in the hotspot")
        worst = enter_address(user, server, Phone(address), address, done)
        expect(worst >= MEMORY_RESERVE, "Not enough memory.")
    finally:
        stop.set()
        serving.join()


def check_servers(address):
    with contextlib.suppress(OSError), socket.create_connection((address, 80), timeout=3):
        raise SetupFailed("The page can be reached from the home network.")
    with socket.socket(socket.AF_INET, socket.SOCK_DGRAM) as client:
        client.settimeout(3)
        question = b"\0\1\1\0\0\1\0\0\0\0\0\0\7example\3com\0\0\1\0\1"
        client.sendto(question, (address, DNS_PORT))
        expect(client.recv(600).endswith(socket.inet_aton(address)), "Names lead elsewhere.")
    phone = Phone(address)
    response, _ = phone.ask("/generate_204", host="connectivitycheck.gstatic.com")
    expect(response.status == 302 and response.headers["Location"] == f"http://{HOST}/", "No redirect.")
    phone.connection.close()


def enter_address(user, server, phone, address, done):
    phone.json("/places", {"country": "DE", "zip": "28195"})
    phone.json("/streets", {"country": "DE", "zip": "28195", "city": "Bremen", "street": "am m"})
    deadline = time.monotonic() + 12
    while "Am Markt" not in phone.json("/streets")["names"]:
        expect(time.monotonic() < deadline, "No suggestions.")
        time.sleep(0.3)
    lowest = [done("street suggested")]
    sizes = {target: len(phone.ask(target)[1]) for target in ("/countries", "/texts", "/state")}
    largest = max(sizes, key=sizes.get)
    print(f"Sizes of the answers: {sizes}")
    times = []
    for _ in range(5):
        since = time.monotonic()
        for target in ("/", "/state", "/texts", "/countries"):
            phone.ask(target)
        times.append(round((time.monotonic() - since) * 1000))
    print(f"Page with all it needs: {sorted(times)[2]} ms")

    def start_check(status):
        server.status = status
        count = len(server.requests)
        expect(phone.json("/address", ADDRESS).get("accepted"), "Refused.")
        return count

    def follow(count, meanwhile):
        """Until the display shows the failure."""
        deadline = time.monotonic() + 20
        while not user.sees("Adresse unbekannt"):
            meanwhile()
            expect(time.monotonic() < deadline, "No result.")
        expect(len(server.requests) == count + 1, "The board has not asked for the dates.")

    with Reloading(address) as load:
        for i in range(CHECKS_WHILE_RELOADING):
            count = start_check(400)
            user.wait_for("Suche Termine")
            user.board.request("redraw")
            follow(count, lambda: phone.json("/state"))
            lowest.append(done(f"address check {i + 1}, page reloaded all the time"))
    print(f"Load: {load.files} files of the page, {load.errors} lost connections")
    expect(load.files > 3 * CHECKS_WHILE_RELOADING, "There was hardly any load.")

    crowded = []

    def occupied(slow, waiting):
        """Whether all places are taken by slow phones with an answer on the way."""
        info = user.board.info()
        for one in [*slow, waiting]:
            one.sip()
        expect(int(info["phones"]) <= MOST_CONNECTIONS, "The board has let more phones in.")
        expect(waiting.received == 0, "A phone has been served in between.")
        return int(info["answering"]) == MOST_CONNECTIONS and all(one.received for one in slow)

    for i in range(CHECKS_WITH_SLOW_PHONES):
        # The board connects for the check, then waits for the encryption until all phones are there.
        server.gate = threading.Event()
        connections = server.connections
        count = start_check(400)
        phone.connection.close()
        deadline = time.monotonic() + 9
        while server.connections == connections or int(user.board.info()["phones"]):
            expect(time.monotonic() < deadline, "The check does not start.")
        slow = [SlowPhone(address, largest) for _ in range(MOST_CONNECTIONS)]
        while not int(user.board.info()["phones"]) == MOST_CONNECTIONS:
            expect(time.monotonic() < deadline, "The phones do not get in.")
        waiting = SlowPhone(address, largest)
        while not occupied(slow, waiting):
            expect(time.monotonic() < deadline, "The phones do not get their answers.")
        user.board.request("watch-memory")
        user.board.request("redraw")
        server.gate.set()

        # From the encryption to the result
        deadline = time.monotonic() + 15
        looks = 0
        while not user.sees("Adresse unbekannt"):
            looks += occupied(slow, waiting)
            expect(all(one.connected for one in slow), "A slow phone has lost its place.")
            expect(time.monotonic() < deadline, "No result.")
        # Several looks, as there is a moment between two answers of a phone.
        expect(looks > 2 and any(occupied(slow, waiting) for _ in range(5)),
               "The phones were done before the check.")
        expect(len(server.requests) == count + 1, "The board has not asked for the dates.")
        crowded.append(done(f"address check {i + 1}, {len(slow)} slow phones and one waiting"))

        for one in slow:
            one.socket.close()
        since = time.monotonic()
        while not waiting.received:
            waiting.sip()
            expect(time.monotonic() - since < 12, "The waiting phone is never served.")
        waiting.socket.close()
    server.gate = None
    print(f"Least free memory with {MOST_CONNECTIONS} slow phones: {min(crowded)} bytes, "
          f"median {sorted(crowded)[len(crowded) // 2]}")
    lowest += crowded

    start_check(200)
    user.wait_for(*BINS, seconds=20)
    expect(phone.json("/state")["step"] == "finished", "The page does not get to the end.")
    lowest.append(done("dates at the display"))
    print(f"Least free memory: {min(lowest)} bytes")
    phone.json("/finished", {})
    phone.connection.close()
    time.sleep(5)
    try:
        UsbPhone(user.board).ask("/state")
    except board_tool.BoardError:
        pass
    else:
        raise SetupFailed("The hotspot is still open.")
    expect(user.board.info()["online"] == "1", "The connection got lost with the hotspot.")
    expect(user.board.info()["hotspot"] == "0", "The hotspot is still open.")
    done("hotspot closed, still online")
    return min(lowest)


def main():
    ssid, password = (Path(name).read_bytes().rstrip(b"\r\n") for name in sys.argv[1:3])
    with board_tool.open_port(board_tool.find_port()) as port:
        user = User(port)
        failed = False
        try:
            run(user, ssid.decode(), password.decode(), "--serve" in sys.argv)
        except (SetupFailed, board_tool.BoardError, OSError, http.client.HTTPException) as error:
            print(f"Failed: {type(error).__name__ if isinstance(error, OSError) else error}", flush=True)
            failed = True
        for key in ("address", "fetch", "response", "done", "today"):
            user.board.save(key)
        if failed:
            user.board.set_wifi(ssid, password)
        user.restart()
        sys.exit(failed)


if __name__ == "__main__":
    main()
