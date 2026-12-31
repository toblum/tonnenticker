"""HTTPS and memory of a board running the developer version: python3 test/network_test.py

The board must be in the same network as this computer, see "board.py wifi". It never calls a real
service: this computer replays a recorded response. It connects to the board and not the other way
round, because firewalls usually block the latter, see src/device/test_relay.h. Its certificate chain has the same
length and key sizes as binable's, because they decide how much memory the check needs. All keys
are made up for each run and only the developer version accepts them.
"""

import contextlib
import datetime
import http.client
import http.server
import ipaddress
import json
import os
import socket
import ssl
import struct
import sys
import tempfile
import threading
import time
import unittest
import zlib

from cryptography import x509
from cryptography.hazmat.primitives import hashes, serialization
from cryptography.hazmat.primitives.asymmetric import rsa

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(ROOT, "scripts"))

import board as board_tool  # noqa: E402

RESPONSE = os.path.join(ROOT, "test", "fixtures", "binable_bremen_town_hall.json")
RELAY_PORT = 8443
ADDRESS = '{"street":"Am Markt","houseNumber":"21","zip":"28195","city":"Bremen","country":"DE"}'
# For a second server, a larger record or a longer list of networks
MEMORY_RESERVE = 20 * 1024
LONGEST_EXTRA_PAUSE_MS = 100  # compared with redrawing the screen without a request


class Chain:
    """Server, issuer, cross-signed root and root."""

    def __init__(self):
        names = ["Test Root", "Test Root 2", "Test Issuer", "Test Server"]
        keys = [None] * 4

        def make_key(i, bits):
            keys[i] = rsa.generate_private_key(public_exponent=65537, key_size=bits)

        makers = [
            threading.Thread(target=make_key, args=item) for item in enumerate((4096, 4096, 2048, 3072))
        ]
        for maker in makers:
            maker.start()
        for maker in makers:
            maker.join()
        self.root_name = self._name(names[0])
        self.root_key = keys[0].public_key()
        self.server_key = keys[3]
        now = datetime.datetime.now(datetime.timezone.utc)
        self.certificates = []
        for i in (3, 2, 1):
            builder = (
                x509.CertificateBuilder()
                .subject_name(self._name(names[i]))
                .issuer_name(self._name(names[i - 1]))
                .public_key(keys[i].public_key())
                .serial_number(x509.random_serial_number())
                .not_valid_before(now - datetime.timedelta(days=1))
                .not_valid_after(now + datetime.timedelta(days=2))
                .add_extension(x509.BasicConstraints(ca=i < 3, path_length=None), critical=True)
            )
            if i == 3:
                host = x509.IPAddress(ipaddress.ip_address("127.0.0.1"))
                builder = builder.add_extension(x509.SubjectAlternativeName([host]), critical=False)
            self.certificates.append(builder.sign(keys[i - 1], hashes.SHA256()))

    @staticmethod
    def _name(text):
        return x509.Name([x509.NameAttribute(x509.NameOID.COMMON_NAME, text)])

    def root_bundle(self):
        """The root in the format of the framework: offsets, then name and key of each root."""
        name = self.root_name.public_bytes()
        key = self.root_key.public_bytes(
            serialization.Encoding.DER, serialization.PublicFormat.SubjectPublicKeyInfo
        )
        return struct.pack("<IHH", 4, len(name), len(key)) + name + key

    def tls_context(self):
        context = ssl.SSLContext(ssl.PROTOCOL_TLS_SERVER)
        pem = serialization.Encoding.PEM
        with tempfile.NamedTemporaryFile() as file:
            file.write(
                self.server_key.private_bytes(
                    pem, serialization.PrivateFormat.PKCS8, serialization.NoEncryption()
                )
            )
            for certificate in self.certificates:
                file.write(certificate.public_bytes(pem))
            file.flush()
            context.load_cert_chain(file.name)
        return context


class StandIn:
    """Answers every POST with the recorded response, in chunks like binable."""

    url = f"https://127.0.0.1:{RELAY_PORT}"  # as seen by the board

    def __init__(self, body):
        self.body = body
        self.requests = []
        self.connections = 0  # with at least one byte from the board
        chain = Chain()
        self.root_bundle = chain.root_bundle()
        self.tls = chain.tls_context()

    def serve(self, board_address, stop):
        """Offers one connection after the other to the board."""
        while not stop.is_set():
            with contextlib.suppress(OSError):  # the board has restarted or refused the certificate
                with socket.create_connection((board_address, RELAY_PORT), timeout=2) as connection:
                    connection.settimeout(0.2)
                    while not stop.is_set():
                        with contextlib.suppress(TimeoutError):
                            if not connection.recv(1, socket.MSG_PEEK):
                                break
                            self.connections += 1
                            connection.settimeout(20)
                            with self.tls.wrap_socket(connection, server_side=True) as secure:
                                Handler(secure, None, self)
                            break


class Handler(http.server.BaseHTTPRequestHandler):
    protocol_version = "HTTP/1.1"
    drops = 0

    def do_POST(self):
        request = self.rfile.read(int(self.headers["Content-Length"]))
        self.server.requests.append(request.decode())
        while self.path == "/drip-headers":
            time.sleep(0.5)
            self.wfile.write(b"HTTP/1.1 200 OK\r\nX-Drip: "[self.drops : self.drops + 1] or b"x")
            self.drops += 1
        self.send_response(200)
        self.send_header("Content-Type", "application/json")
        self.send_header("Transfer-Encoding", "chunked")
        self.end_headers()
        body = self.server.body
        half = len(body) // 2
        self._chunk(body[:half])
        if self.path == "/slow":
            time.sleep(4)
        if self.path == "/broken":
            self.close_connection = True
            return
        # A server that never comes to an end, until the board hangs up
        while self.path == "/drip":
            time.sleep(0.5)
            self._chunk(b" ")
        while self.path == "/endless":
            self._chunk(b" " * 512)
        self._chunk(body[half:])
        self._chunk(b"")

    def _chunk(self, data):
        self.wfile.write(b"%x\r\n%s\r\n" % (len(data), data))
        self.wfile.flush()

    def log_message(self, *_):
        pass


class NetworkTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        with open(RESPONSE, "rb") as file:
            cls.body = file.read()
        collections = json.loads(cls.body)["collections"]
        cls.dates = sum(len(collection["dates"]) for collection in collections.values())
        cls.server = StandIn(cls.body)
        cls.port = board_tool.open_port(board_tool.find_port())
        cls.addClassCleanup(cls.port.close)

        # Otherwise the app itself may ask a real service during a test.
        board_tool.Board(cls.port).save("address")

    def setUp(self):
        board_tool.reset(self.port)
        time.sleep(2)
        self.board = board_tool.Board(self.port)
        self.board.wait_until_online()
        self.board_address = self.board.request("relay")
        stop = threading.Event()
        server = threading.Thread(target=self.server.serve, args=(self.board_address, stop))
        server.start()
        self.addCleanup(server.join)
        self.addCleanup(stop.set)

    def show_main_screen(self):
        self.board.trust(self.server.root_bundle)
        self.assert_complete(self.board.fetch(self.server.url, ADDRESS))
        self.board.show_dates(datetime.datetime(2026, 12, 30, 12).timestamp())

    def assert_complete(self, result):
        self.assertEqual(200, result["status"], result)
        self.assertEqual(len(self.body), result["bytes"])
        self.assertEqual(zlib.crc32(self.body), result["crc"])
        self.assertEqual(self.dates, result["pickups"])

    def fetch_repeatedly(self, count, name):
        """Prints the worst values of all requests. The app redraws everything during each one."""
        self.board.info()
        self.board.request("redraw")
        time.sleep(0.5)
        before = self.board.info()
        results = []
        for i in range(count):
            self.board.start_fetch(self.server.url, ADDRESS)
            self.board.request("redraw")
            time.sleep(0.4)  # most likely during the check of the certificate
            self.board.request("redraw")
            results.append(self.board.wait_for_fetch())
        after = self.board.info()
        for result in results:
            self.assert_complete(result)
        lowest = {key: min(r[key] for r in results) for key in ("low_free", "low_block", "https_stack")}
        longest = {key: max(r[key] for r in results) for key in ("ms", "pause_ms")}
        # Columns: screen, requests, then free memory / largest block before, at the worst moment and
        # after; longest request; longest pause of the app without / with a request; unused stack of
        # the request / of the app
        print(
            f"\n| {name} | {count} | {before['free']} / {before['block']} "
            f"| {lowest['low_free']} / {lowest['low_block']} | {after['free']} / {after['block']} "
            f"| {longest['ms']} ms "
            f"| {before['pause_ms']} ms / {longest['pause_ms']} ms "
            f"| {lowest['https_stack']} / {after['app_stack']} |"
        )
        # Closed TCP connections stay in memory for two minutes, also those of relay and web server.
        self.assertGreater(int(after["free"]), int(before["free"]) - 8 * 1024, "memory is lost")
        self.assertGreater(lowest["low_free"], MEMORY_RESERVE)
        self.assertLess(longest["pause_ms"], int(before["pause_ms"]) + LONGEST_EXTRA_PAUSE_MS)

    def assert_refused(self, url):
        connections = self.server.connections
        result = self.board.fetch(url, ADDRESS)
        self.assertEqual(connections + 1, self.server.connections, "the board never got through")
        self.assertEqual((0, 0), (result["status"], result["bytes"]))
        self.assertEqual([], self.server.requests, "the board sent the address")

    def test_refuses_an_unknown_issuer(self):
        self.server.requests.clear()
        self.assert_refused(self.server.url)

    def test_refuses_a_certificate_for_another_host(self):
        self.server.requests.clear()
        self.board.trust(self.server.root_bundle)
        self.assert_refused(self.server.url.replace("127.0.0.1", "localhost"))

    def test_refuses_an_expired_certificate_once_the_time_is_known(self):
        self.server.requests.clear()
        self.board.trust(self.server.root_bundle)
        for days in (-30, 30):
            self.board.set_time(int(time.time()) + days * 24 * 3600)
            self.assert_refused(self.server.url)
        self.board.set_time(0)
        self.assert_complete(self.board.fetch(self.server.url, ADDRESS))
        self.board.set_time(int(time.time()))
        self.assert_complete(self.board.fetch(self.server.url, ADDRESS))

    def test_finds_time_and_network_by_itself(self):
        self.assert_time_is_right()
        self.board.simulate_outage(True)
        time.sleep(15)  # at least one failed attempt
        self.assertEqual("0", self.board.info()["online"])
        self.board.simulate_outage(False)
        self.board.wait_until_online(30)

        # A start without network: no time either, until the network is back
        for _ in range(10):
            board_tool.reset(self.port)
            time.sleep(0.3)
            self.board.simulate_outage(True)
            time.sleep(1)
            if int(self.board.info()["time"]) < 1000:  # otherwise the network was faster
                break
        time.sleep(5)
        info = self.board.info()
        self.assertEqual("0", info["online"])
        self.assertLess(int(info["time"]), 1000)
        self.board.simulate_outage(False)
        self.board.wait_until_online(30)
        self.assert_time_is_right()

    def assert_time_is_right(self):
        deadline = time.monotonic() + 15
        while int(self.board.info()["time"]) < 1_000_000_000:
            self.assertLess(time.monotonic(), deadline, "the board does not learn the time")
            time.sleep(0.5)
        self.assertAlmostEqual(time.time(), int(self.board.info()["time"]), delta=3)

    def test_reports_an_incomplete_response(self):
        self.board.trust(self.server.root_bundle)
        result = self.board.fetch(self.server.url + "/broken", ADDRESS)
        self.assertEqual(0, result["status"])
        self.assertGreater(result["bytes"], 0)
        self.assert_complete(self.board.fetch(self.server.url, ADDRESS))

    def test_gives_up_on_a_response_without_an_end(self):
        self.board.trust(self.server.root_bundle)
        endless = self.board.fetch(self.server.url + "/endless", ADDRESS)
        self.assertEqual(0, endless["status"])
        self.assertLess(endless["bytes"], 65 * 1024)
        for path in ("/drip", "/drip-headers"):
            with self.subTest(path):
                dripping = self.board.fetch(self.server.url + path, ADDRESS)
                self.assertEqual(0, dripping["status"])
                self.assertAlmostEqual(30_000, dripping["ms"], delta=3000)
        self.assert_complete(self.board.fetch(self.server.url, ADDRESS))

    def test_a_refused_request_does_not_disturb_the_running_one(self):
        self.board.trust(self.server.root_bundle)
        self.board.start_fetch(self.server.url + "/slow", ADDRESS)
        time.sleep(3)  # the certificate, the worst moment for the memory, is over
        with self.assertRaises(board_tool.BoardError):
            self.board.start_fetch(self.server.url, ADDRESS)
        with self.assertRaises(board_tool.BoardError):
            self.board.trust(self.server.root_bundle)
        disturbed = self.board.wait_for_fetch()
        self.assert_complete(disturbed)
        undisturbed = self.board.fetch(self.server.url, ADDRESS)
        self.assert_complete(undisturbed)
        self.assertAlmostEqual(undisturbed["low_free"], disturbed["low_free"], delta=12 * 1024)

    def test_app_reacts_during_a_request(self):
        self.board.trust(self.server.root_bundle)
        before = self.board.request("screen-checksum")
        self.board.start_fetch(self.server.url + "/slow", ADDRESS)
        self.board.tap(160, 200)
        self.assertNotEqual(before, self.board.request("screen-checksum"))
        self.assertIsNone(self.board.fetch_result(), "the request was over before the tap")

    def test_memory_with_main_screen(self):
        self.show_main_screen()
        self.fetch_repeatedly(20, "Oberfläche und WLAN")
        self.assertEqual(ADDRESS, self.server.requests[-1])

    def test_memory_during_setup(self):
        """Access point, web server under load and a form with a keyboard at the same time."""
        self.board.trust(self.server.root_bundle)
        self.assert_complete(self.board.fetch(self.server.url, ADDRESS))
        print("\n" + self.board.request("setup-load", timeout=10))
        stop = threading.Event()
        pages = []

        def load_pages():
            while not stop.is_set():
                with contextlib.suppress(OSError, http.client.HTTPException):
                    connection = http.client.HTTPConnection(self.board_address, timeout=3)
                    with contextlib.closing(connection):
                        connection.request("GET", "/")
                        response = connection.getresponse()
                        page = response.read()
                        if response.status == 200 and page.startswith(b"<p>Tonnenticker</p>"):
                            pages.append(page)
                time.sleep(0.05)

        browser = threading.Thread(target=load_pages)
        browser.start()
        try:
            self.fetch_repeatedly(20, "zusätzlich Hotspot, Webserver, Tastatur")
        finally:
            stop.set()
            browser.join()
        print(f"{len(pages)} pages from the board's web server")
        self.assertGreater(len(pages), 20, "there was hardly any load")


if __name__ == "__main__":
    unittest.main()
