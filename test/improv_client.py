"""The browser's side of Improv, as ESP Web Tools speaks it: https://www.improv-wifi.com/serial/"""

import time

HEADER = b"IMPROV\x01"
STATE, ERROR, COMMAND, RESULT = 1, 2, 3, 4
CONNECT, ASK_STATE, ASK_INFO, ASK_NETWORKS = 1, 2, 3, 4
READY, PROVISIONING, PROVISIONED = 2, 3, 4


class ImprovError(Exception):
    """Never contains anything secret."""


def encode(kind, data):
    packet = HEADER + bytes([kind, len(data)]) + data
    return packet + bytes([sum(packet) & 0xFF]) + b"\n"


def with_length(data):
    return bytes([len(data)]) + data


def strings(data):
    """Splits the content of a result into its parts."""
    parts, rest = [], data[2:]
    while rest:
        parts.append(rest[1 : 1 + rest[0]])
        rest = rest[1 + rest[0] :]
    return parts


class Improv:
    def __init__(self, port):
        self.port = port
        self.received = b""  # all of it, to look for secrets
        self.position = 0

    def command(self, number, data=b""):
        self.port.write(encode(COMMAND, bytes([number]) + with_length(data)))

    def packet(self, seconds):
        """Returns type and data of the next packet, or None after this time."""
        deadline = time.monotonic() + seconds
        while time.monotonic() < deadline:
            start = self.received.find(b"\n" + HEADER, self.position)
            if start >= 0 and len(self.received) > start + 9:
                end = start + 10 + self.received[start + 9]
                if len(self.received) > end:
                    self.position = end + 1
                    if sum(self.received[start + 1 : end]) & 0xFF != self.received[end]:
                        raise ImprovError("A packet arrived damaged.")
                    return self.received[start + 8], self.received[start + 10 : end]
            self.received += self.port.read(max(1, self.port.in_waiting))
        return None

    def wait_for(self, kind, seconds, first_byte=None):
        """Returns the data of the next packet of this type. Errors end the wait."""
        deadline = time.monotonic() + seconds
        while time.monotonic() < deadline:
            packet = self.packet(deadline - time.monotonic())
            if packet is None:
                break
            if packet[0] == ERROR and packet[1] != b"\0":
                raise ImprovError(f"The device reports error {packet[1][0]}.")
            if packet[0] == kind and first_byte in (None, packet[1][0]):
                return packet[1]
        raise ImprovError("No answer.")

    def state(self, seconds=10):
        """Asks every second, like the browser, because the device may still be starting."""
        for _ in range(seconds):
            self.command(ASK_STATE)
            try:
                state = self.wait_for(STATE, 1)[0]
            except ImprovError:
                continue
            if state == PROVISIONED:
                self.wait_for(RESULT, 1, ASK_STATE)
            return state
        raise ImprovError("The device does not speak Improv.")

    def info(self):
        self.command(ASK_INFO)
        return [part.decode() for part in strings(self.wait_for(RESULT, 2, ASK_INFO))]

    def networks(self):
        """Returns name, signal and whether it is secured, all as bytes."""
        self.command(ASK_NETWORKS)
        found = []
        while network := strings(self.wait_for(RESULT, 20, ASK_NETWORKS)):
            found.append(network)
        return found

    def connect(self, ssid, password):
        self.command(CONNECT, with_length(ssid) + with_length(password))
        self.wait_for(RESULT, 45, CONNECT)
