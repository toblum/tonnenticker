"""Runs the built simulator like a developer would: open the page, look, touch."""

import http.client
import os
import re
import struct
import subprocess
import tempfile
import time
import unittest
import zlib

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
SIMULATOR = os.path.join(ROOT, ".pio", "build", "simulator", "program")


def decode_png(data):
    """Returns width, height and RGB rows. Fails on any checksum error."""
    assert data[:8] == b"\x89PNG\r\n\x1a\n"
    position, compressed, header = 8, b"", None
    while position < len(data):
        length, kind = struct.unpack(">I4s", data[position : position + 8])
        body = data[position + 8 : position + 8 + length]
        (crc,) = struct.unpack(">I", data[position + 8 + length : position + 12 + length])
        assert crc == zlib.crc32(kind + body)
        if kind == b"IHDR":
            header = struct.unpack(">IIBBBBB", body)
        elif kind == b"IDAT":
            compressed += body
        position += 12 + length
    width, height = header[:2]
    assert header[2:] == (8, 2, 0, 0, 0)
    raw = zlib.decompress(compressed)
    stride = width * 3 + 1
    assert len(raw) == stride * height
    rows = [raw[y * stride : (y + 1) * stride] for y in range(height)]
    assert all(row[0] == 0 for row in rows)
    return width, height, [row[1:] for row in rows]


class SimulatorTest(unittest.TestCase):
    def setUp(self):
        self.start("--response", "")

    def start(self, *options):
        self.process = subprocess.Popen(
            [SIMULATOR, "--port", "0", "--time", "2027-03-08T14:59", *options],
            stdout=subprocess.PIPE,
            text=True,
            cwd=ROOT,
        )
        self.port = int(re.search(r"http://localhost:(\d+)", self.process.stdout.readline())[1])
        self.addCleanup(self.stop, self.process)

    def stop(self, process):
        process.terminate()
        process.wait(5)
        process.stdout.close()

    def request(self, method, path):
        connection = http.client.HTTPConnection("127.0.0.1", self.port, timeout=5)
        try:
            connection.request(method, path, body="" if method == "POST" else None)
            response = connection.getresponse()
            return response, response.read()
        finally:
            connection.close()

    def screen(self):
        response, body = self.request("GET", "/screen.png")
        self.assertEqual(200, response.status)
        return body

    def test_shows_the_screen_in_320x240(self):
        response, page = self.request("GET", "/")
        self.assertEqual(200, response.status)
        self.assertIn(b"screen.png", page)

        width, height, rows = decode_png(self.screen())
        self.assertEqual((320, 240), (width, height))
        self.assertGreater(len(set(rows)), 20)

    def test_reacts_to_touch(self):
        before = self.screen()
        self.request("POST", "/touch?x=80&y=200")
        time.sleep(0.2)
        self.request("POST", "/release")
        time.sleep(0.5)
        self.assertNotEqual(before, self.screen())

    def test_quick_clicks_stay_separate(self):
        before = self.screen()
        for x, y in ((80, 200), (160, 5)):  # as one touch this would be a drag off the button
            self.request("POST", f"/touch?x={x}&y={y}")
            self.request("POST", "/release")
        time.sleep(0.7)
        self.assertTrue(before != self.screen())

    def test_starts_again_like_a_new_device_after_a_reset(self):
        time.sleep(0.5)
        new = self.screen()
        self.start()
        time.sleep(0.5)
        dates = self.screen()
        # a free spot, "Auf Werkseinstellungen zurücksetzen", and the red button for three seconds
        for x, y, seconds in ((160, 20, 0.2), (160, 215, 0.2), (240, 200, 3.3)):
            self.request("POST", f"/touch?x={x}&y={y}")
            time.sleep(seconds)
            self.request("POST", "/release")
            time.sleep(0.5)
        self.assertTrue(new != dates)
        self.assertTrue(new == self.screen())

    def test_shows_how_bright_the_display_is(self):
        self.start()

        def backlight():
            return int(self.request("GET", "/revision")[1].split()[1])

        time.sleep(0.5)
        self.assertEqual(255, backlight())
        self.assertEqual(204, self.request("POST", "/light?value=4000")[0].status)
        deadline = time.monotonic() + 12  # only light that lasts counts
        while backlight() == 255:
            self.assertLess(time.monotonic(), deadline)
            time.sleep(0.2)

    def test_an_idle_connection_does_not_block_others(self):
        idle = http.client.HTTPConnection("127.0.0.1", self.port, timeout=5)
        idle.connect()
        self.addCleanup(idle.close)
        self.screen()

    def test_rejects_unknown_requests(self):
        self.assertEqual(404, self.request("GET", "/nothing")[0].status)
        self.assertEqual(400, self.request("POST", "/touch?x=999&y=0")[0].status)


class ScreenshotTest(unittest.TestCase):
    def screenshot(self, *options):
        with tempfile.TemporaryDirectory() as directory:
            path = os.path.join(directory, "screen.png")
            subprocess.run(
                [SIMULATOR, "--time", "2027-03-08T14:59", "--screenshot", path, *options],
                check=True,
                timeout=10,
                cwd=ROOT,
            )
            with open(path, "rb") as file:
                return decode_png(file.read())

    def test_saves_an_image_and_exits(self):
        self.assertEqual((320, 240), self.screenshot()[:2])

    def test_shows_the_stored_response_in_the_chosen_language(self):
        german = self.screenshot()
        self.assertNotEqual(german, self.screenshot("--language", "en"))
        self.assertNotEqual(german, self.screenshot("--response", ""))


if __name__ == "__main__":
    unittest.main()
