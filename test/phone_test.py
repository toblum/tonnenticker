"""Sets up a board running the developer version with the page for phones, and measures the memory.

  python3 test/phone_test.py SSID_FILE PASSWORD_FILE [--serve]

This computer cannot join the hotspot, so the board passes its requests on, see HotspotRelay in
src/device/test_relay.h: over USB for the network and its password, later over the home network with
as much load as a phone can cause. Instead of binable and OpenPLZ this computer answers, encrypted
and with recorded answers. Name and password never appear in the output. Ends with a working
connection and without an address. With --serve it stops at the address and prints where a browser
finds the page.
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
CHECKS = 12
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
    """Somebody who keeps reloading the page. Together with the phone that follows the state these are
    all the connections the relay can take: each needs three of the 16 sockets of the board."""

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


def run(user, ssid, password, serve):
    board = user.board
    started = time.monotonic()

    def done(what):
        info = board.info()
        print(f"{time.monotonic() - started:5.1f} s  {what}, memory: {info['free']} free, "
              f"{info['low_free']} at worst, largest block {info['low_block']} at worst", flush=True)
        board.request("watch-memory")
        return int(info["low_free"])

    for key in ("address", "time_zone", "fetch", "response", "done", "today", "hotspot"):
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
    board.request("hotspot-relay")
    board.trust(server.root_bundle)
    board.request("stand-in " + base64.b64encode(server.url.encode()).decode())
    stop = threading.Event()
    serving = threading.Thread(target=server.serve, args=(address, stop))
    serving.start()
    try:
        if serve:
            print(f"Page for a browser at port {WEB_PORT} of the board. Enter ends this.")
            Path(ROOT / ".pio/board_address.txt").write_text(address)  # not for the log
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
        expect(client.recv(600).endswith(socket.inet_aton("127.0.0.1")), "Names lead elsewhere.")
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
    states = 0

    def until(condition, what, seconds=20):
        nonlocal states
        deadline = time.monotonic() + seconds
        while not condition(phone.json("/state")):
            states += 1
            expect(time.monotonic() < deadline, what)
            time.sleep(0.1)

    with Reloading(address) as load:
        for i in range(CHECKS):
            server.status = 400
            count = len(server.requests)
            expect(phone.json("/address", ADDRESS).get("problem") is None, "Refused.")
            user.wait_for("Suche Termine")
            user.board.request("redraw")
            until(lambda _: len(server.requests) > count, "The board does not ask for the dates.")
            until(lambda state: "failure" in state, "No explanation on the page.")
            user.wait_for("Adresse unbekannt")
            lowest.append(done(f"address check {i + 1}"))
        server.status = 200
        phone.json("/address", ADDRESS)
        until(lambda state: state["step"] == "finished", "The page does not get to the end.")
        user.wait_for(*BINS)
        lowest.append(done("dates at the display"))
    print(f"Load: {load.files} files of the page, {states} states, {load.errors} lost connections")
    expect(load.files > 3 * CHECKS, "There was hardly any load.")
    print(f"Least free memory: {min(lowest)} bytes, median of the checks {sorted(lowest[1:-1])[CHECKS // 2]}")

    time.sleep(5)
    try:
        UsbPhone(user.board).ask("/state")
    except board_tool.BoardError:
        pass
    else:
        raise SetupFailed("The hotspot is still open.")
    expect(user.board.info()["online"] == "1", "The connection got lost with the hotspot.")
    done("hotspot closed, still online")
    return min(lowest)


def main():
    ssid, password = (Path(name).read_bytes().rstrip(b"\r\n") for name in sys.argv[1:3])
    with board_tool.open_port(board_tool.find_port()) as port:
        user = User(port)
        failed = False
        try:
            run(user, ssid.decode(), password.decode(), "--serve" in sys.argv)
        except (SetupFailed, board_tool.BoardError) as error:
            print(f"Failed: {error}", flush=True)
            failed = True
        for key in ("address", "time_zone", "fetch", "response", "done", "today"):
            user.board.save(key)
        if failed:
            user.board.set_wifi(ssid, password)
        user.restart()
        sys.exit(failed)


if __name__ == "__main__":
    main()
