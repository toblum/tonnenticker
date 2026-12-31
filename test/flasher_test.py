"""Tests the published firmware on a board, exactly as the web flasher installs it.

  python3 test/flasher_test.py SITE SSID_FILE PASSWORD_FILE   the site from build_flasher.py
  python3 test/flasher_test.py --running SSID_FILE PASSWORD_FILE
                                                              only Improv, with any firmware

Flashes the files of the manifest, sets the WiFi up with Improv, flashes again without erasing and
compares the settings. Name and password never appear in the output. Ends with a working connection.
"""

import json
import subprocess
import sys
import time
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(ROOT / "scripts"))

import board as board_tool  # noqa: E402
from esptool.cmds import detect_chip  # noqa: E402
from improv_client import PROVISIONED, READY, Improv, ImprovError  # noqa: E402

SETTINGS = (0x3F0000, 0x10000)  # see partitions.csv

started = time.monotonic()


def done(what):
    print(f"{time.monotonic() - started:5.1f} s  {what}", flush=True)


def check(condition, problem):
    if not condition:
        raise ImprovError(problem)


def settings_checksum(port_name):
    """Calculated by the board, so the settings never leave it. It stays in the bootloader."""
    chip = detect_chip(port_name)
    try:
        return chip.run_stub().flash_md5sum(*SETTINGS)
    finally:
        chip._port.close()


def flash(port_name, site):
    manifest = json.loads((site / "manifest.json").read_text())
    (build,) = manifest["builds"]
    files = []
    for part in build["parts"]:
        files += [hex(part["offset"]), str(site / part["path"])]
    for baud in (460800, 460800, 230400, 115200):
        # What ESP Web Tools does: keep the settings of the image, erase nothing else
        command = [sys.executable, "-m", "esptool", "--chip", "esp32", "--port", port_name]
        command += ["--baud", str(baud), "--after", "no-reset", "write-flash"]
        command += ["--flash-mode", "keep", "--flash-freq", "keep", "--flash-size", "keep", *files]
        if subprocess.run(command, stdout=subprocess.DEVNULL).returncode == 0:
            return manifest
        done(f"flashing at {baud} baud failed, trying again")
    raise ImprovError("Flashing failed.")


def test_improv(improv, ssid, password):
    networks = improv.networks()
    check(ssid in [network[0] for network in networks], "The network is not in the list.")
    done(f"{len(networks)} networks found, ours is one of them")

    before = improv.state()
    try:
        improv.connect(ssid, b"test-xxxxx")
        raise SystemExit("Connected with a wrong password.")
    except ImprovError as error:
        check("error 3" in str(error), "Wrong answer to a wrong password.")
    check(improv.state() == before, "A failure changed the state.")
    done("wrong password rejected")

    improv.connect(ssid, password)
    check(improv.state() == PROVISIONED, "Connected, but the state says otherwise.")
    done("connected")


def restart(port, improv):
    board_tool.reset(port)
    time.sleep(0.5)
    port.reset_input_buffer()
    check(improv.state() == PROVISIONED, "The WiFi is forgotten after a restart.")


def check_secrets(improv, ssid, password):
    lists = improv.received.count(ssid)
    check(password not in improv.received, "The password came back.")
    done(f"password never sent back, name of the network only in lists ({lists} times)")


def main():
    site = None if sys.argv[1] == "--running" else Path(sys.argv[1])
    ssid, password = (Path(name).read_bytes().rstrip(b"\r\n") for name in sys.argv[2:4])
    port_name = board_tool.find_port()

    manifest = None
    if site:
        manifest = flash(port_name, site)
        done("flashed the published files")
    with board_tool.open_port(port_name) as port:
        improv = Improv(port)
        if site:
            board_tool.reset(port)
            time.sleep(0.5)
        state = improv.state()
        check(state in (READY, PROVISIONED), f"Unexpected state {state}.")
        info = improv.info()
        done(f"{info[0]} {info[1]} on {info[2]}")
        check(not site or info[:2] == [manifest["name"], manifest["version"]],
              "Name and version differ from the manifest.")
        test_improv(improv, ssid, password)
        restart(port, improv)
        check_secrets(improv, ssid, password)
    if not site:
        return

    before = settings_checksum(port_name)
    flash(port_name, site)
    check(settings_checksum(port_name) == before, "Flashing changed the settings.")
    done("flashed again without erasing, settings are the same byte for byte")
    with board_tool.open_port(port_name) as port:
        restart(port, Improv(port))
        done("still knows the WiFi")


if __name__ == "__main__":
    try:
        main()
    except ImprovError as error:
        sys.exit(f"Failed: {error}")
