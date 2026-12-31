"""Tests brightness, night mode and rotation on a board running the developer version:

  python3 test/brightness_test.py

Only simulates the light in the room and the finger, but reads the pin of the backlight and the memory
of the display. Whether that looks right is for a human, see docs/abnahme.md. Removes the address, the
dates and the settings stored on the board, but keeps the WiFi.
"""

import json
import time
import unittest

import board_test
from board_test import board_tool, decode_png

NIGHT = 1799190000  # 5 January 2027, 23:00:00 UTC, midnight in Bremen
DAY = 1799168400  # 5 January 2027, 17:00:00 UTC
RESPONSE = json.dumps(
    {"typeMap": {}, "collections": {"paper": {"dates": ["2027-01-06", "2027-01-20"]}}}
)
FULL, DIMMEST = 255, 32


class BrightnessTest(board_test.BoardCase):
    def start(self, settings="", now=DAY):
        """With one setting, because a value sent over USB cannot contain a line break."""
        for key in ("done", "fetch"):
            self.board.save(key)
        self.board.save("response", RESPONSE)
        self.board.save("settings", settings)
        self.restart()
        self.board.set_time(now)
        time.sleep(0.6)
        self.addCleanup(self.board.save, "settings")

    def level(self):
        return int(self.board.info()["backlight"])

    def picture(self):
        """Rows of RGB pixels, as they are on the glass."""
        return decode_png(board_tool.png(self.board.screenshot()))[2]

    def watch(self, seconds):
        levels = []
        end = time.monotonic() + seconds
        while time.monotonic() < end:
            levels.append(self.level())
        return levels

    def wait_for(self, level):
        end = time.monotonic() + 20
        while self.level() != level:
            self.assertLess(time.monotonic(), end, f"Never at {level}")

    def test_the_real_sensor_does_not_let_the_display_flicker(self):
        """The display shines on it, so this is a loop. It may take its time to settle."""
        self.start()
        end = time.monotonic() + 20
        seen = []
        while time.monotonic() < end:
            info = self.board.info()
            seen.append((int(info["light"]), int(info["backlight"])))
        lights, levels = zip(*seen)
        print(f"Sensor: {min(lights)} to {max(lights)}, backlight: {min(levels)} to {max(levels)}")
        steps = [after - before for before, after in zip(levels, levels[1:]) if after != before]
        turns = sum((a > 0) != (b > 0) for a, b in zip(steps, steps[1:]))
        self.assertLessEqual(turns, 1, "Up and down in the same light")

    def test_follows_the_light(self):
        self.start()
        self.addCleanup(self.board.simulate_light)
        self.board.simulate_light(0)  # whatever the real one is
        self.wait_for(FULL)
        self.board.simulate_light(4000)
        dimming = self.watch(14)
        self.assertEqual(DIMMEST, dimming[-1])
        self.assertEqual(sorted(dimming, reverse=True), dimming)
        self.assertGreater(len(set(dimming)), 10)
        self.board.simulate_light(0)
        self.assertEqual(FULL, self.watch(14)[-1])

    def test_follows_the_light_while_the_led_pulses(self):
        """The LED is real. The sensor sees it as it does in a dim room."""
        self.start()
        self.addCleanup(self.board.simulate_light)
        self.board.simulate_light(0)
        self.wait_for(FULL)
        brightest = 0
        end = time.monotonic() + 16
        while time.monotonic() < end:
            info = self.board.info()
            led = sum(map(int, info["led"].split(",")))
            brightest = max(brightest, led)
            self.board.simulate_light(660 - led)
        self.assertGreater(brightest, 200)
        self.assertLess(self.level(), 150)

    def test_a_fixed_brightness_ignores_the_light(self):
        self.addCleanup(self.board.simulate_light)
        self.start("auto_brightness 0")
        self.board.simulate_light(4000)
        self.assertEqual({204}, set(self.watch(9)))

    def test_the_night_is_dark_and_a_tap_only_wakes(self):
        self.start("night_mode 1", NIGHT)
        self.assertGreater(self.level(), 25)  # has just been started
        for hold_seconds in (0.1, 4):
            self.board.skip_time(40)
            time.sleep(0.8)
            self.assertEqual(0, self.level())
            self.assertEqual([0, 0, 0], self.brightest_led())
            self.board.touch(160, 200)  # on "done"
            time.sleep(hold_seconds)
            self.board.release()
            time.sleep(0.9)
            self.assertGreater(self.level(), 25)
            self.assertIsNotNone(self.board.locate("Abholung erledigt"))
        self.board.tap(160, 200)
        time.sleep(0.5)
        self.assertIsNotNone(self.board.locate("Erledigt"))
        self.board.tap(266, 32)  # and back
        self.board.set_time(DAY)
        self.board.skip_time(40)
        time.sleep(0.8)
        self.assertGreater(self.level(), 25)
        self.assertGreater(self.brightest_led()[2], 100)

    def test_a_finger_still_there_after_a_long_silence_presses_nothing(self):
        self.start("night_mode 1", NIGHT)
        self.addCleanup(self.board.release)
        self.board.skip_time(40)
        time.sleep(0.8)
        self.assertEqual(0, self.level())
        self.board.touch(160, 200)  # on "done"
        time.sleep(0.2)
        self.board.lose_touch_chip()
        time.sleep(21)
        self.board.touch(160, 200)
        time.sleep(0.2)
        self.board.release()
        time.sleep(0.9)
        self.assertIsNotNone(self.board.locate("Abholung erledigt"))
        self.board.tap(160, 200)
        time.sleep(0.5)
        self.assertIsNotNone(self.board.locate("Erledigt"))

    def test_picture_and_touch_turn_together(self):
        self.start()
        upright = self.picture()
        self.start("rotated 1")
        turned = self.picture()
        self.assertNotEqual(upright, turned)
        pixels = [bytes(row[i : i + 3]) for row in upright for i in range(0, len(row), 3)]
        self.assertTrue(b"".join(reversed(pixels)) == b"".join(turned))
        self.assertIsNotNone(self.board.locate("Abholung erledigt"))
        self.board.tap(160, 200)  # where the button is without the rotation
        time.sleep(0.4)
        self.assertIsNone(self.board.locate("Erledigt"))
        self.start("rotated 1")
        self.board.tap(100, 239 - 200)  # and where it is now
        time.sleep(0.4)
        self.assertIsNotNone(self.board.locate("Erledigt"))


if __name__ == "__main__":
    unittest.main()
