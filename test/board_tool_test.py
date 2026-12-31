"""Checks scripts/board.py without a board: python3 test/board_tool_test.py"""

import os
import subprocess
import sys
import tempfile
import unittest

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
MAC = ":".join(["3c", "61", "05", "1a", "2b", "4c"])  # made up


class FlashTest(unittest.TestCase):
    def test_hides_the_mac_address_that_esptool_prints(self):
        with tempfile.TemporaryDirectory() as directory:
            with open(os.path.join(directory, "esptool.py"), "w") as file:
                file.write(f"import sys\nprint('MAC:   {MAC}')\nprint('BASE MAC {MAC.upper()}!',")
                file.write(" file=sys.stderr)\nprint('Hash of data verified.')\n")
            result = subprocess.run(
                [sys.executable, os.path.join(ROOT, "scripts", "board.py"), "--port", "none",
                 "flash", "dev"],
                env={**os.environ, "PYTHONPATH": directory},
                capture_output=True,
                text=True,
            )
        output = result.stdout + result.stderr
        self.assertEqual(0, result.returncode, output)
        self.assertIn("Hash of data verified.", output)
        self.assertNotIn(MAC, output.lower())


if __name__ == "__main__":
    unittest.main()
