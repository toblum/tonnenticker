"""Short check of a board running the developer version: python3 test/board_test.py

Needs the built simulator, because the board has to show exactly the same pictures. The clock of
the board must not be set, so run it right after flashing.
"""

import http.client
import os
import random
import re
import subprocess
import sys
import time
import unittest

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(ROOT, "scripts"))

import board as board_tool  # noqa: E402
from simulator_test import SIMULATOR, decode_png  # noqa: E402


class LossyPort:
    """Passes everything on to the real port, but drops or flips some of the received bytes."""

    def __init__(self, port, faults):
        self.port, self.faults, self.random = port, faults, random.Random(3)

    def __getattr__(self, name):
        return getattr(self.port, name)

    def read(self, size):
        data = bytearray(self.port.read(size))
        if data and self.faults and self.random.random() < 0.05:
            self.faults -= 1
            position = self.random.randrange(len(data))
            if self.faults % 2:
                del data[position]
            else:
                data[position] ^= 1
        return bytes(data)


class Simulator:
    """Offers the same functions as the board."""

    def __init__(self):
        self.process = subprocess.Popen(
            # The board has no dates stored either.
            [SIMULATOR, "--port", "0", "--time", "unknown", "--response", ""],
            stdout=subprocess.PIPE,
            text=True,
        )
        self.port = int(re.search(r"http://localhost:(\d+)", self.process.stdout.readline())[1])
        time.sleep(0.5)

    def _request(self, method, path):
        connection = http.client.HTTPConnection("127.0.0.1", self.port, timeout=5)
        connection.request(method, path)
        body = connection.getresponse().read()
        connection.close()
        return body

    def picture(self):
        return decode_png(self._request("GET", "/screen.png"))

    def tap(self, x, y):
        self._request("POST", f"/touch?x={x}&y={y}")
        time.sleep(0.15)
        self._request("POST", "/release")
        time.sleep(0.5)

    def stop(self):
        self.process.terminate()
        self.process.wait(5)
        self.process.stdout.close()


class BoardTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.port = board_tool.open_port(board_tool.find_port())
        cls.addClassCleanup(cls.port.close)
        board_tool.reset(cls.port)
        time.sleep(2.5)
        cls.board = board_tool.Board(cls.port)

    def test_chips_answer(self):
        info = self.board.info()
        self.assertEqual("ILI9341", info["display"])
        self.assertEqual("b7", info["touch_id"], "expected a CST820")
        self.assertTrue(0 < int(info["light"]) < 4095, info["light"])

    def test_shows_and_does_the_same_as_the_simulator(self):
        simulator = Simulator()
        self.addCleanup(simulator.stop)
        pictures = []
        for tap in (None, (160, 200), (160, 200)):
            if tap:
                simulator.tap(*tap)
                self.board.tap(*tap)
            picture = decode_png(board_tool.png(self.board.screenshot()))
            self.assertTrue(simulator.picture() == picture, f"different picture after {tap}")
            pictures.append(picture)
        self.assertNotEqual(pictures[0], pictures[1], "the tap did nothing")

    def test_opening_the_port_does_not_restart_the_board(self):
        before = int(self.board.info()["uptime_ms"])
        with board_tool.open_port(self.port.name) as second:
            after = int(board_tool.Board(second).info()["uptime_ms"])
        self.assertGreater(after, before)

    def test_screenshot_survives_a_lossy_connection(self):
        clean = self.board.screenshot()
        lossy = LossyPort(self.port, faults=4)
        board = board_tool.Board(lossy)
        self.assertEqual(clean, board.screenshot())
        self.assertEqual(0, lossy.faults)
        self.assertGreater(board.repeats, 0)

    def test_test_pattern_reads_back_in_the_right_colors(self):
        before = self.board.screenshot()
        self.board.request("pattern")
        pixels = self.board.screenshot()
        self.assertNotEqual(before, pixels)
        middle = 100 * 320 * 2
        colors = [pixels[middle + x * 2 : middle + x * 2 + 2] for x in range(26, 320, 53)]
        self.assertEqual(
            [0xF800, 0x07E0, 0x001F, 0xFFE0, 0xFFFF, 0x0000],
            [int.from_bytes(color, "little") for color in colors],
        )
        board_tool.reset(self.port)  # the app does not know that it has to redraw
        time.sleep(2.5)

    def test_rejects_points_outside_the_screen(self):
        with self.assertRaises(board_tool.BoardError):
            self.board.touch(320, 0)


if __name__ == "__main__":
    unittest.main()
