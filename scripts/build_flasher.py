#!/usr/bin/env python3
"""Puts the web flasher and the files of a release together.

  build_flasher.py VERSION DIRECTORY [--local]

Needs the built release variant and downloads ESP Web Tools and the fonts, each checked against a
checksum. DIRECTORY must not exist yet. Afterwards it holds:

  site/                              the page with everything it needs, also the firmware
  tonnenticker-VERSION.bin           the firmware alone, for an update over WiFi
  tonnenticker-VERSION-flasher.zip   site/ as one file
  SHA256SUMS

Only the published variant ever gets in. Firmware contains the paths of the computer it was built
on, so this fails outside of CI. --local allows them, for tests on this computer only.
"""

import argparse
import hashlib
import io
import json
import os
import re
import shutil
import sys
import tarfile
import urllib.request
from pathlib import Path

import privacy_check

ROOT = Path(__file__).resolve().parent.parent
BUILD = ROOT / ".pio/build/release"
LIBRARIES = ROOT / ".pio/libdeps/release"
PLATFORMIO = Path(os.environ.get("PLATFORMIO_CORE_DIR", Path.home() / ".platformio"))

# Offset in the flash and source of each part. The settings behind them stay untouched, see
# partitions.csv.
PARTS = {
    "bootloader.bin": (0x1000, BUILD / "bootloader.bin"),
    "partitions.bin": (0x8000, BUILD / "partitions.bin"),
    "boot_app0.bin": (
        0xE000,
        PLATFORMIO / "packages/framework-arduinoespressif32/tools/partitions/boot_app0.bin",
    ),
    "firmware.bin": (0x10000, BUILD / "firmware.bin"),
}

WEB_TOOLS = (
    "https://registry.npmjs.org/esp-web-tools/-/esp-web-tools-10.5.2.tgz",
    "35681b4f1910a95f51a592ad9701f059ff60d2902ad94df9e1ad7ee59ab6b7ca",
)
FONTS = "https://raw.githubusercontent.com/google/fonts/a04e6ec99c9aed70c07bcefd8ef4de8b17673cdc/ofl/barlowsemicondensed/"
FONT_FILES = {
    "BarlowSemiCondensed-Medium.ttf": "4998b693a190b76f2b11315844345a8546c1e2e6a320905507a9eed04edf8b48",
    "BarlowSemiCondensed-SemiBold.ttf": "bd299f4bc5b44d30be8d42e9bad3a5df7d66af1cd55d0ed72a8b8916360a1424",
}

# Directories of a person, not those of the machines that build this firmware and its libraries
HOME_PATH = re.compile(rb"(?:/home/|/Users/|[A-Za-z]:[\\/]+Users[\\/]+)(?!runner[/\\])[^/\\\0]+")


def download(url, checksum):
    with urllib.request.urlopen(url, timeout=60) as response:
        data = response.read()
    if hashlib.sha256(data).hexdigest() != checksum:
        sys.exit(f"Unexpected content: {url}")
    return data


def add_web_tools(site):
    (site / "esp-web-tools").mkdir()
    prefix = "package/dist/web/"
    with tarfile.open(fileobj=io.BytesIO(download(*WEB_TOOLS))) as archive:
        for member in archive:
            name = member.name.removeprefix(prefix)
            if member.isfile() and name != member.name and re.fullmatch(r"[\w.-]+\.js", name):
                (site / "esp-web-tools" / name).write_bytes(archive.extractfile(member).read())
        return archive.extractfile("package/LICENSE").read().decode()


def licenses(web_tools_license):
    fonts = ROOT / "lib/core/src/fonts"
    # The license is the comment at the top of the source file.
    qr_code = (LIBRARIES / "lvgl/src/libs/qrcode/qrcodegen.c").read_text()
    qr_code_license = re.sub(r"^ \* ?", "", qr_code[3 : qr_code.index("*/")], flags=re.M)
    texts = [
        ("ESP Web Tools", web_tools_license),
        ("LVGL", (LIBRARIES / "lvgl/LICENCE.txt").read_text()),
        ("QR Code generator", qr_code_license),
        ("LovyanGFX", (LIBRARIES / "LovyanGFX/license.txt").read_text()),
        ("Barlow", (fonts / "OFL-Barlow.txt").read_text()),
        ("Font Awesome Free", (fonts / "OFL-FontAwesome.txt").read_text()),
    ]
    text = (ROOT / "web/bundled-licenses.txt").read_text()
    return text + "".join(f"\n--- {name} ---\n\n{license.strip()}\n" for name, license in texts)


def build_site(site, version):
    for name in ("style.css", "device-de.png", "device-en.png"):
        shutil.copy(ROOT / "web" / name, site / name)
    shutil.copy(ROOT / "assets/icon.svg", site)
    (site / "en").mkdir()
    for name in ("index.html", "en/index.html"):
        page = (ROOT / "web" / name).read_text()
        (site / name).write_text(page.replace("{{VERSION}}", version))

    (site / "fonts").mkdir()
    for name, checksum in FONT_FILES.items():
        (site / "fonts" / name).write_bytes(download(FONTS + name, checksum))
    (site / "licenses.txt").write_text(licenses(add_web_tools(site)))

    # The version in the path, so that no browser mixes files of two releases
    firmware = site / "firmware" / version
    firmware.mkdir(parents=True)
    for name, (_, source) in PARTS.items():
        shutil.copy(source, firmware / name)
    manifest = {
        "name": "Tonnenticker",  # as the device calls itself, see improv.cpp
        "version": version,
        # Without this, a device that does not answer would lose its settings without a question.
        "new_install_prompt_erase": True,
        "builds": [
            {
                "chipFamily": "ESP32",
                "parts": [
                    {"path": f"firmware/{version}/{name}", "offset": offset}
                    for name, (offset, _) in PARTS.items()
                ],
            }
        ],
    }
    (site / "manifest.json").write_text(json.dumps(manifest, indent=2) + "\n")


def private_contents(directory, allow_paths):
    """Yields file and kind, never the content."""
    terms = [term.encode() for term in privacy_check.private_terms()]
    for file in sorted(path for path in directory.rglob("*") if path.is_file()):
        data = file.read_bytes()
        name = file.relative_to(directory)
        if not allow_paths and HOME_PATH.search(data):
            yield f"{name}: path of a home directory"
        if any(term in data.lower() for term in terms):
            yield f"{name}: private term"


def main():
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("version")
    parser.add_argument("directory", type=Path)
    parser.add_argument("--local", action="store_true")
    options = parser.parse_args()
    version, directory = options.version, options.directory
    if not re.fullmatch(r"\d+\.\d+\.\d+", version):
        sys.exit("The version must look like 1.2.3.")
    # Otherwise the page would offer the same update again and again.
    if f"\0{version}\0".encode() not in (BUILD / "firmware.bin").read_bytes():
        sys.exit(f"Build the release variant with TONNENTICKER_VERSION={version} first.")

    site = directory / "site"
    site.mkdir(parents=True)
    build_site(site, version)
    findings = list(private_contents(site, options.local))
    if findings:
        shutil.rmtree(site)
        sys.exit("\n".join(["Not fit for publication:", *findings]))

    shutil.copy(BUILD / "firmware.bin", directory / f"tonnenticker-{version}.bin")
    shutil.make_archive(directory / f"tonnenticker-{version}-flasher", "zip", site)
    files = sorted(path for path in directory.iterdir() if path.is_file())
    sums = [f"{hashlib.sha256(file.read_bytes()).hexdigest()}  {file.name}\n" for file in files]
    (directory / "SHA256SUMS").write_text("".join(sums))
    print(f"{site}: version {version}")


if __name__ == "__main__":
    main()
