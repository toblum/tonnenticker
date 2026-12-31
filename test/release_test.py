"""Proves that the published firmware has no test functions, see docs/adr/0003.

Needs both built variants. The developer version must contain every trace, otherwise the search
itself would be broken.
"""

import os
import unittest

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))

# Commands understood over USB, and names in the symbol table of the program
COMMANDS = [b"screen-checksum", b"pixels %d", b"touch %d", b"led %d", b"time %lld", b"save %15s",
            b"wifi-credentials", b"trust-test-root", b"fetch-result", b"serve-at-home",
            b"serve-inside", b"stand-in", b"phone-ask", b"show-dates",
            b"forget-wifi", b"locate-text", b"wifi-outage", b"touch-test",
            b"watch-memory", b"skip-time", b"lose-touch-chip",
            b"simulate-light"]
FUNCTIONS = [b"DevConsole", b"simulated_touch", b"report_touches", b"Touch: %ld",
             b"DevicePlatform8read_row", b"MemoryProbe",
             b"UsbPhone", b"TestRelay", b"set_stand_in", b"set_credentials", b"simulate_outage", b"skip_time"]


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


if __name__ == "__main__":
    unittest.main()
