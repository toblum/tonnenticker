"""Lends the USB port of the board to flasher_browser_test.mjs, one JSON object per line."""

import base64
import json
import sys
import threading
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent.parent / "scripts"))

import board as board_tool  # noqa: E402


def pass_on(port):
    while True:
        data = port.read(max(1, port.in_waiting))
        if data:
            print(base64.b64encode(data).decode(), flush=True)


def main():
    with board_tool.open_port(board_tool.find_port()) as port:
        threading.Thread(target=pass_on, args=(port,), daemon=True).start()
        for line in sys.stdin:
            request = json.loads(line)
            if "data" in request:
                port.write(base64.b64decode(request["data"]))
            if request.get("dtr") is not None:
                port.dtr = request["dtr"]
            if request.get("rts") is not None:
                port.rts = request["rts"]


if __name__ == "__main__":
    main()
