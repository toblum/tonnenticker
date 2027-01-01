"""Short check of a board running the developer version: python3 test/board_test.py

Needs the built simulator, because the board has to show exactly the same pictures. Removes the
address and the dates stored on the board, but keeps the WiFi. For the setup by touch see
setup_test.py.
"""

import http.client
import json
import os
import random
import re
import subprocess
import sys
import tempfile
import time
import unittest
from datetime import datetime, timezone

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

    def __init__(self, time_and_date="unknown", response=""):
        self.process = subprocess.Popen(
            [SIMULATOR, "--port", "0", "--time", time_and_date, "--response", response],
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


class BoardCase(unittest.TestCase):
    """The board and what to do with it, for other tests, too."""

    @classmethod
    def setUpClass(cls):
        cls.port = board_tool.open_port(board_tool.find_port())
        cls.addClassCleanup(cls.port.close)
        cls.board = board_tool.Board(cls.port)
        cls.start_empty()
        cls.addClassCleanup(cls.board.save, "language", "de")

    @classmethod
    def restart(cls):
        board_tool.reset(cls.port)
        time.sleep(0.5)
        cls.board.info()  # answers once the app runs
        time.sleep(0.3)

    @classmethod
    def start_empty(cls):
        for key in ("address", "fetch", "response", "done", "today", "language", "settings"):
            cls.board.save(key)
        cls.restart()
        cls.board.set_time(0)
        time.sleep(0.2)

    def brightest_led(self):
        seen = []
        end = time.monotonic() + 3.5  # a little more than one pulse
        while time.monotonic() < end:
            seen.append([int(value) for value in self.board.info()["led"].split(",")])
        return max(seen, key=sum)


class BoardTest(BoardCase):
    def test_chips_answer(self):
        info = self.board.info()
        self.assertEqual("ILI9341", info["display"])
        self.assertEqual("b7", info["touch_id"], "expected a CST820")
        # In bright light the sensor reads exactly 0, so this cannot tell it from a short circuit. At the
        # other end, 4095 means that nothing pulls the pin down: no sensor, or total darkness.
        self.assertLess(int(info["light"]), 4095, "The light sensor is missing or it is pitch dark.")

    def test_a_new_device_shows_the_same_as_the_simulator(self):
        simulator = Simulator()
        self.addCleanup(simulator.stop)
        picture = decode_png(board_tool.png(self.board.screenshot()))
        self.assertTrue(simulator.picture() == picture)

    def test_done_ends_the_reminder_and_survives_a_restart(self):
        evening = datetime(2027, 1, 5, 17, 0, tzinfo=timezone.utc)
        response = json.dumps(
            {"typeMap": {}, "collections": {"paper": {"dates": ["2027-01-06", "2027-01-20"]}}}
        )
        with tempfile.NamedTemporaryFile("w", suffix=".json") as file:
            file.write(response)
            file.flush()
            simulator = Simulator("2027-01-05T18:00", file.name)
        self.addCleanup(simulator.stop)
        self.addCleanup(self.start_empty)

        def restart():
            self.restart()
            self.board.set_time(int(evening.timestamp()))
            time.sleep(0.5)

        def assert_same_picture():
            picture = decode_png(board_tool.png(self.board.screenshot()))
            self.assertTrue(simulator.picture() == picture)

        self.board.save("response", response)
        restart()
        assert_same_picture()
        red, green, blue = self.brightest_led()
        self.assertGreater(blue, 100)
        self.assertGreater(blue, 3 * max(red, green))

        for board in (simulator, self.board):
            board.tap(160, 200)  # done
        assert_same_picture()
        self.assertEqual([0, 0, 0], self.brightest_led())

        restart()
        assert_same_picture()
        self.assertEqual([0, 0, 0], self.brightest_led())

        for board in (simulator, self.board):
            board.tap(266, 32)  # and back
        assert_same_picture()
        self.assertGreater(self.brightest_led()[2], 100)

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
        self.restart()  # the app does not know that it has to redraw

    def test_rejects_points_outside_the_screen(self):
        with self.assertRaises(board_tool.BoardError):
            self.board.touch(320, 0)

    def test_rejects_rows_outside_the_screen(self):
        for first, rows in ((-1, 1), (240, 1), (233, 8), (2**31 - 1, 8), (0, 9)):
            with self.assertRaisesRegex(board_tool.BoardError, "out of range"):
                self.board.request(f"pixels {first} {rows}")
        self.assertTrue(self.board.request("pixels 232 8"))


if __name__ == "__main__":
    unittest.main()
