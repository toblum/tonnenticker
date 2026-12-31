#!/usr/bin/env python3
"""Prints built firmware sizes as a Markdown table. Fails if one does not fit its slot.

Usage: firmware_size.py dev release
"""

import csv
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent


def app_slots():
    with open(ROOT / "partitions.csv", encoding="utf-8") as file:
        rows = csv.reader(line for line in file if not line.startswith("#"))
        return [int(row[4], 0) for row in rows if row[1].strip() == "app"]


def main():
    slots = app_slots()
    if len(slots) != 2 or slots[0] != slots[1]:
        sys.exit("ADR 0002 requires two firmware slots of equal size.")

    print("| Variante | Größe | Bereich | belegt | frei |")
    print("|---|---:|---:|---:|---:|")
    fits = True
    for variant in sys.argv[1:]:
        size = (ROOT / ".pio" / "build" / variant / "firmware.bin").stat().st_size
        fits = fits and size <= slots[0]
        print(
            f"| {variant} | {size / 1024:.0f} KB | {slots[0] / 1024:.0f} KB "
            f"| {size / slots[0]:.1%} | {(slots[0] - size) / 1024:.0f} KB |"
        )
    if not fits:
        sys.exit("Firmware does not fit its slot.")


if __name__ == "__main__":
    main()
