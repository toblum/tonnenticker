"""Proves that the published firmware has no test functions, see docs/adr/0003.

Needs both built variants. The developer version must contain every trace, otherwise the search
itself would be broken.
"""

import os
import unittest

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))

# Commands understood over USB, and names in the symbol table of the program. Left out are info, pin,
# fetch, pattern and release: such short words also occur elsewhere in the published firmware.
COMMANDS = [b"screen-checksum", b"pixels %d", b"touch %d", b"led %d", b"time %lld", b"save %15s",
            b"wifi-credentials", b"trust-test-root", b"fetch-result", b"serve-at-home",
            b"serve-inside", b"stand-in", b"phone-ask", b"phone-answer", b"show-dates", b"redraw", b"relay",
            b"forget-wifi", b"locate-text", b"wifi-outage", b"touch-test",
            b"watch-memory", b"skip-time", b"test-fault", b"lose-touch-chip",
            b"simulate-light"]
FUNCTIONS = [b"DevConsole", b"simulated_touch", b"report_touches", b"Touch: %ld", b"Touch ended",
             b"DevicePlatform8read_row", b"MemoryProbe",
             b"UsbPhone", b"TestRelay", b"set_stand_in", b"set_credentials", b"simulate_outage", b"skip_time",
             b"has_fault"]


def build_output(variant, file):
    with open(os.path.join(ROOT, ".pio", "build", variant, file), "rb") as binary:
        return binary.read()


class ReleaseTest(unittest.TestCase):
    def assert_only_in_dev(self, file, traces):
        dev, release = build_output("dev", file), build_output("release", file)
        for trace in traces:
            with self.subTest(trace):
                self.assertTrue(trace in dev, "missing in dev")
                self.assertFalse(trace in release, "found in release")

    def test_commands_are_missing(self):
        self.assert_only_in_dev("firmware.bin", COMMANDS)

    def test_functions_are_missing(self):
        self.assert_only_in_dev("firmware.elf", FUNCTIONS)

    def test_images_are_accepted_as_an_update(self):
        """Its own name at the place where devices look for it, see firmware_update.cpp."""
        for variant in ("dev", "release"):
            image = build_output(variant, "firmware.bin")
            self.assertEqual((image[0], image[12], image[23]), (0xE9, 0, 1))
            self.assertEqual(image[32:36], b"\x32\x54\xcd\xab")
            self.assertEqual(image[80:112].rstrip(b"\0"), b"tonnenticker-2432S024C")
            self.assertTrue(image[48:80].rstrip(b"\0"), "no version")
            self.assertLessEqual(len(image), 0x1F0000)


if __name__ == "__main__":
    unittest.main()
