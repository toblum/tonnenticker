"""Runs the PC tests of the app core in parallel and as a whole. Build them first:

  pio test -e test --without-testing && python3 test/pc_tests.py [PROGRAM]

Fails on a crash, on a failed test, and if any test in the sources has not been run.
"""

import re
import subprocess
import sys
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
GROUPS = [["setup", "improv"], ["address", "web_server", "wifi_and_reset", "pending_reset"],
          ["main_screen", "reminder", "settings"], ["fetch", "phone", "update", "brightness"]]


def run(program, groups):
    """Returns the number of tests passed. Prints what went wrong."""
    result = subprocess.run([program, *groups], cwd=ROOT, capture_output=True, timeout=300)
    output = (result.stdout + result.stderr).decode(errors="replace")
    summary = re.search(r"^(\d+) Tests 0 Failures 0 Ignored", output, re.M)
    if result.returncode == 0 and summary:
        return int(summary[1])
    print(f"{' '.join(groups) or 'all'}: exit code {result.returncode}")
    print("\n".join(line for line in output.splitlines() if ":PASS" not in line)[-4000:])
    return None


def main():
    program = sys.argv[1] if len(sys.argv) > 1 else ROOT / ".pio/build/test/program"
    sources = "".join(path.read_text("utf-8") for path in (ROOT / "test/test_app").glob("*.cpp"))
    expected = len(re.findall(r"^\s*RUN_TEST\(", sources, re.M))
    with ThreadPoolExecutor(4) as pool:
        counts = list(pool.map(lambda groups: run(program, groups), GROUPS))
    # In one process, too: a test may only fail after those before it.
    whole = run(program, [])
    print(f"In parts: {counts}, as a whole: {whole}, in the sources: {expected}")
    sys.exit(None in counts or sum(counts) != expected or whole != expected)


if __name__ == "__main__":
    main()
