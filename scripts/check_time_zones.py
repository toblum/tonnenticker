#!/usr/bin/env python3
"""Compares the time zones in countries.cpp with the time zone database.

  check_time_zones.py ZONE_TAB ZONEINFO_DIRECTORY

Both come from https://www.iana.org/time-zones; the directory is what `zic -b slim -d` writes.
Fails if a country lacks a rule that applies somewhere in it, or has one that applies nowhere.
"""

import re
import sys
from pathlib import Path

SOURCE = Path(__file__).resolve().parent.parent / "lib" / "core" / "src" / "countries.cpp"
# The same clock, but understood by the C library of the ESP32
SAME = {"IST-1GMT0,M10.5.0,M3.5.0/1": "GMT0IST,M3.5.0/1,M10.5.0"}


def main():
    zone_tab, zoneinfo = Path(sys.argv[1]), Path(sys.argv[2])
    expected = {}
    for line in zone_tab.read_text(encoding="utf-8").splitlines():
        if line.startswith("#"):
            continue
        code, _, zone = line.split("\t")[:3]
        rule = (zoneinfo / zone).read_bytes().rstrip(b"\n").rsplit(b"\n", 1)[1].decode()
        expected.setdefault(code, {}).setdefault(SAME.get(rule, rule), []).append(zone)

    source = SOURCE.read_text(encoding="utf-8")
    constants = dict(re.findall(r'constexpr char (\w+)\[\] = "([^"]+)"', source))
    constants["kCentralEurope"] = "CET-1CEST,M3.5.0,M10.5.0/3"
    table = source[source.index("kCountries[] = {") : source.index("kLikelyInGerman")]
    parts = re.split(r'\n    \{"([A-Z]{2})", ', table)[1:]
    problems = 0
    for code, entry in zip(parts[::2], parts[1::2]):
        rules = {constants.get(rule, rule.strip('"'))
                 for rule in re.findall(r'\{"[^"]*", (\w+|"[^"]+")\}', entry)}
        for rule in expected[code].keys() - rules:
            print(f"{code}: missing {rule} for {', '.join(expected[code][rule])}")
            problems += 1
        for rule in rules - expected[code].keys():
            print(f"{code}: {rule} applies nowhere")
            problems += 1
    print(f"{len(parts) // 2} countries, {problems} problems")
    sys.exit(bool(problems))


if __name__ == "__main__":
    main()
