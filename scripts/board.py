#!/usr/bin/env python3
"""Talks to a board running the developer version over USB.

  board.py flash dev|release        write a built firmware, keeps the settings
  board.py info                     chip IDs, light sensor, memory
  board.py screenshot FILE.png      what the display memory holds
  board.py tap X Y                  touch and let go, 320x240, origin top left
  board.py touch X Y / release      the same in two steps, for dragging and holding
  board.py touch-test               shows where the finger touches, until Ctrl+C
  board.py wifi SSID_FILE PASSWORD_FILE
                                    stores the credentials on the board and connects
  board.py forget-wifi              removes them; the setup starts there after the next start
  board.py fetch URL [JSON]         HTTPS request by the board: result, time and memory
  board.py led RED GREEN BLUE       0 to 255 each
  board.py light [VALUE]            as if the sensor saw this, 0 is bright, 4095 dark; without a
                                    value the sensor counts again
  board.py outage on|off            the board loses its network, or can find it again
  board.py time UNIX_SECONDS        set the clock until the next start, 0 makes it unknown
  board.py save KEY [FILE]          store a short value, or remove it; used after the next start
  board.py pattern                  test pattern for the acceptance checklist
  board.py log [SECONDS] [--reset]  serial output, optionally from the start

The port comes from --port, TONNENTICKER_PORT or the only CH340 connected.
Every request and answer carries a checksum and is repeated if lost, see src/device/dev_console.h.
"""

import argparse
import base64
import contextlib
import os
import re
import struct
import subprocess
import sys
import termios
import time
import zlib
from pathlib import Path

import serial
from serial.tools import list_ports

ROOT = Path(__file__).resolve().parent.parent
WIDTH, HEIGHT = 320, 240
BAUD = 115200
CH340 = 0x1A86
ROWS_PER_REQUEST = 8
ATTEMPTS = 6
MAC_ADDRESS = re.compile(r"\b[0-9a-f]{2}([:-])(?:[0-9a-f]{2}\1){4,6}[0-9a-f]{2}\b", re.I)
ANSWER = re.compile(rb"@(\d+) ([0-9a-f]{8}) (.*)")


class BoardError(Exception):
    pass


def find_port():
    if os.environ.get("TONNENTICKER_PORT"):
        return os.environ["TONNENTICKER_PORT"]
    ports = [port.device for port in list_ports.comports() if port.vid == CH340]
    if len(ports) != 1:
        raise BoardError(f"Found {len(ports)} boards, choose one with --port.")
    return ports[0]


def open_port(name):
    # Leaves DTR and RTS as the system sets them: switching them one by one resets the board.
    port = serial.Serial(name, BAUD, timeout=0.05)
    settings = termios.tcgetattr(port.fileno())
    settings[2] &= ~termios.HUPCL  # keep the lines when closing, for the same reason
    termios.tcsetattr(port.fileno(), termios.TCSANOW, settings)
    return port


def encode(data):
    return base64.b64encode(data).decode()


class Board:
    def __init__(self, port):
        self.port = port
        self.id = int(time.time() * 1000) % 1_000_000  # answers to an earlier run never match
        self.repeats = 0

    def request(self, command, timeout=2.0):
        """Returns the data of the answer. Error messages never contain the command."""
        self.id += 1
        prefix = b"%d " % self.id
        body = command.encode()
        line = b"\n@%s%08x %s\n" % (prefix, zlib.crc32(prefix + body), body)
        for attempt in range(ATTEMPTS):
            self.repeats += attempt > 0
            self.port.write(line)
            answer = self._read_answer(prefix, timeout)
            if answer is not None:
                status, _, data = answer.partition(" ")
                if status != "ok":
                    raise BoardError(f"The board refused: {data}")
                return data
        raise BoardError("No answer. Is the developer version running?")

    def _read_answer(self, prefix, timeout):
        """Returns None if the answer is missing or damaged."""
        deadline = time.monotonic() + timeout
        buffer = b""
        while time.monotonic() < deadline:
            buffer += self.port.read(max(1, self.port.in_waiting))
            *lines, buffer = buffer.split(b"\n")
            for line in lines:
                if line.startswith(b"Touch: "):  # not where: it may have been a password
                    print("Somebody has touched the display. That may disturb a test.", flush=True)
                match = ANSWER.search(line)
                if not match or match[1] + b" " != prefix:
                    continue
                if zlib.crc32(prefix + match[3]) != int(match[2], 16):
                    return None
                return match[3].decode()
        return None

    def info(self):
        return dict(field.split("=") for field in self.request("info").split())

    def screenshot(self):
        """Returns 320x240 little-endian RGB565 pixels."""
        for _ in range(ATTEMPTS):
            pixels = b"".join(self._rows(y) for y in range(0, HEIGHT, ROWS_PER_REQUEST))
            if zlib.crc32(pixels) == int(self.request("screen-checksum"), 16):
                return pixels
        raise BoardError("The screen keeps changing.")

    def _rows(self, first):
        runs = base64.b64decode(self.request(f"pixels {first} {ROWS_PER_REQUEST}"))
        pixels = b"".join(runs[i + 1 : i + 3] * runs[i] for i in range(0, len(runs), 3))
        if len(pixels) != WIDTH * ROWS_PER_REQUEST * 2:
            raise BoardError("The board sent an incomplete row.")
        return pixels

    def set_wifi(self, ssid, password):
        """Takes bytes. They only ever appear in the request to the board."""
        self.request(f"wifi-credentials {encode(ssid)} {encode(password)}", timeout=5)

    def locate(self, text):
        """Returns where to tap for a label or key with this text, or None. It may be secret."""
        point = self.request(f"locate-text {encode(text.encode())}")
        return tuple(int(value) for value in point.split()) or None

    def wait_until_online(self, seconds=60):
        """The router may reject the first attempts to join. The next ones come every few seconds."""
        deadline = time.monotonic() + seconds
        while self.info()["online"] != "1":
            if time.monotonic() > deadline:
                raise BoardError("The board has no network connection.")
            time.sleep(0.5)

    def trust(self, bundle):
        """Replaces the root certificates until the next restart."""
        for offset in range(0, len(bundle), 300):
            self.request(f"trust-test-root {offset} {encode(bundle[offset : offset + 300])}")
        self.request("trust-test-root done")

    def start_fetch(self, url, json=""):
        self.id += 1
        self.request(f"fetch {self.id} {encode(url.encode())} {encode(json.encode())}")

    def fetch_result(self):
        """Returns None while the request is running."""
        result = self.request("fetch-result")
        if result == "running":
            return None
        fields = dict(field.split("=") for field in result.split())
        return {name: int(value, 16 if name == "crc" else 10) for name, value in fields.items()}

    def fetch(self, url, json=""):
        self.start_fetch(url, json)
        return self.wait_for_fetch()

    def wait_for_fetch(self, seconds=60):
        deadline = time.monotonic() + seconds
        while time.monotonic() < deadline:
            time.sleep(0.1)
            result = self.fetch_result()
            if result:
                return result
        raise BoardError("The request does not end.")

    def show_dates(self, utc_time):
        """Shows the dates of the latest response as they look at the given time."""
        self.request(f"show-dates {int(utc_time)}")

    def simulate_outage(self, outage):
        """The board loses its network, or can find it again. Ends with a restart."""
        for _ in range(ATTEMPTS):
            with contextlib.suppress(BoardError):  # it is just trying to connect
                return self.request(f"wifi-outage {int(outage)}")
            time.sleep(1)
        raise BoardError("The WiFi driver stays busy.")

    def skip_time(self, seconds):
        """To the app it looks as if so much time had passed. The clock does not change."""
        self.id += 1
        self.request(f"skip-time {self.id} {seconds}")

    def set_time(self, unix_seconds):
        self.request(f"time {unix_seconds}")

    def save(self, key, value=""):
        """At most about 450 characters without line breaks."""
        self.request(f"save {key} {value}")

    def touch(self, x, y):
        self.request(f"touch {x} {y}")

    def release(self):
        self.request("release")

    def lose_touch_chip(self):
        """As if the touch chip did not answer any more, until the next touch() or release()."""
        self.request("lose-touch-chip")

    def simulate_light(self, light=None):
        """As if the sensor saw this: 0 is daylight, several thousand is dark. None ends that."""
        self.request("simulate-light" if light is None else f"simulate-light {light}")

    def tap(self, x, y):
        self.touch(x, y)
        time.sleep(0.15)  # the app looks for touches about every 15 ms and needs to see them twice
        self.release()
        time.sleep(0.5)  # until button animations have finished


def run_masked(command):
    """Shows the output without the MAC address, which identifies the board."""
    with subprocess.Popen(
        command, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True, errors="replace"
    ) as process:
        for line in process.stdout:
            print(MAC_ADDRESS.sub("(hidden)", line), end="", flush=True)
    return process.returncode


def flash(port_name, variant):
    """esptool verifies every part. USB forwarding sometimes loses data, so repeat and slow down."""
    build = ROOT / ".pio" / "build" / variant
    core = Path(os.environ.get("PLATFORMIO_CORE_DIR", Path.home() / ".platformio"))
    boot_app0 = core / "packages/framework-arduinoespressif32/tools/partitions/boot_app0.bin"
    parts = {
        "0x1000": build / "bootloader.bin",
        "0x8000": build / "partitions.bin",
        "0xe000": boot_app0,
        "0x10000": build / "firmware.bin",
    }
    files = [str(value) for part in parts.items() for value in part]
    for baud in (460800, 460800, 230400, 115200):
        command = [sys.executable, "-m", "esptool", "--chip", "esp32", "--port", port_name]
        command += ["--baud", str(baud), "write-flash", *files]
        if run_masked(command) == 0:
            return
        print(f"Flashing at {baud} baud failed.", file=sys.stderr)
    raise BoardError("Flashing failed.")


def reset(port):
    port.dtr = False
    port.rts = True
    time.sleep(0.1)
    port.rts = False
    time.sleep(0.05)


def png(pixels):
    raw = bytearray()
    for y in range(HEIGHT):
        raw.append(0)
        for (color,) in struct.iter_unpack("<H", pixels[y * WIDTH * 2 : (y + 1) * WIDTH * 2]):
            red, green, blue = color >> 11, color >> 5 & 63, color & 31
            raw += bytes((red << 3 | red >> 2, green << 2 | green >> 4, blue << 3 | blue >> 2))

    def chunk(kind, body):
        return struct.pack(">I", len(body)) + kind + body + struct.pack(">I", zlib.crc32(kind + body))

    header = struct.pack(">IIBBBBB", WIDTH, HEIGHT, 8, 2, 0, 0, 0)
    return (
        b"\x89PNG\r\n\x1a\n"
        + chunk(b"IHDR", header)
        + chunk(b"IDAT", zlib.compress(bytes(raw)))
        + chunk(b"IEND", b"")
    )


def show_log(port, seconds):
    deadline = time.monotonic() + seconds if seconds else None
    while deadline is None or time.monotonic() < deadline:
        sys.stdout.write(port.read(max(1, port.in_waiting)).decode(errors="replace"))
        sys.stdout.flush()


def main():
    parser = argparse.ArgumentParser(
        description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter
    )
    parser.add_argument("--port")
    commands = parser.add_subparsers(dest="command", required=True)
    for name in ("info", "release", "pattern", "forget-wifi", "touch-test"):
        commands.add_parser(name)
    commands.add_parser("flash").add_argument("variant", choices=("dev", "release"))
    commands.add_parser("screenshot").add_argument("file")
    for name in ("tap", "touch"):
        command = commands.add_parser(name)
        command.add_argument("x", type=int)
        command.add_argument("y", type=int)
    wifi = commands.add_parser("wifi")
    wifi.add_argument("ssid_file", type=Path)
    wifi.add_argument("password_file", type=Path)
    fetch = commands.add_parser("fetch")
    fetch.add_argument("url")
    fetch.add_argument("json", nargs="?", default="")
    led = commands.add_parser("led")
    for color in ("red", "green", "blue"):
        led.add_argument(color, type=int)
    commands.add_parser("light").add_argument("value", type=int, nargs="?")
    commands.add_parser("outage").add_argument("state", choices=("on", "off"))
    commands.add_parser("time").add_argument("seconds", type=int)
    save = commands.add_parser("save")
    save.add_argument("key")
    save.add_argument("file", nargs="?")
    log = commands.add_parser("log")
    log.add_argument("seconds", type=float, nargs="?")
    log.add_argument("--reset", action="store_true")
    options = parser.parse_args()

    port_name = options.port or find_port()
    if options.command == "flash":
        flash(port_name, options.variant)
        return
    with open_port(port_name) as port:
        board = Board(port)
        if options.command == "info":
            for name, value in board.info().items():
                print(f"{name}: {value}")
        elif options.command == "screenshot":
            image = png(board.screenshot())
            with open(options.file, "wb") as file:
                file.write(image)
            print(f"{options.file}, {board.repeats} repeated transfers")
        elif options.command == "tap":
            board.tap(options.x, options.y)
        elif options.command == "touch":
            board.touch(options.x, options.y)
        elif options.command == "log":
            if options.reset:
                reset(port)
            show_log(port, options.seconds)
        elif options.command == "touch-test":
            board.request("touch-test 1")
            try:
                show_log(port, None)
            finally:
                board.request("touch-test 0")
        elif options.command == "wifi":
            files = (options.ssid_file, options.password_file)
            board.set_wifi(*(file.read_bytes().rstrip(b"\r\n") for file in files))
            board.wait_until_online()
            print("Connected.")
        elif options.command == "fetch":
            for name, value in board.fetch(options.url, options.json).items():
                print(f"{name}: {value}")
        elif options.command == "light":
            board.simulate_light(options.value)
        elif options.command == "outage":
            board.simulate_outage(options.state == "on")
        elif options.command == "time":
            board.set_time(options.seconds)
        elif options.command == "save":
            board.save(options.key, Path(options.file).read_text().strip() if options.file else "")
        elif options.command == "led":
            board.request(f"led {options.red} {options.green} {options.blue}")
        else:
            board.request(options.command)


if __name__ == "__main__":
    try:
        main()
    except (BoardError, serial.SerialException) as error:
        sys.exit(str(error))
    except KeyboardInterrupt:
        pass
