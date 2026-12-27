"""Small streaming benchmark worker. The driver owns HTTP and response validation."""
import re
import struct
import sys

U = struct.Struct("<I")
END = re.compile(rb"(?:^|\n)data:[ \t]*\[DONE\][ \t]*\r?\n")
EVENT = re.compile(rb"\n(?=\r?\n)")
MAX_RECORD = 65536


class Scan:
    def __init__(self):
        self.tail = b""
        self.done = False
        self.events = 0

    def feed(self, chunk):
        data = self.tail + chunk
        # The station router carries 64 bytes across HTTP reads.
        self.done = self.done or bool(END.search(data))
        self.events += len(EVENT.findall(data[max(0, len(self.tail) - 2):]))
        if self.tail.endswith(b"\n\n"):
            self.events -= 1
        self.tail = data[-64:]
        safe = self.tail.endswith((b"\n\n", b"\n\r\n"))
        return (self.events % 64) * 4 + 2 * self.done + safe


def run():
    src, dst = sys.stdin.buffer, sys.stdout.buffer

    def take(n):
        buf = src.read(n)
        if len(buf) != n:
            raise EOFError("short record")
        return buf

    def send(data):
        dst.write(data)
        dst.flush()

    repeats, = U.unpack(take(4))
    if repeats > 10000:
        raise ValueError("repeats")
    packets = []
    state = Scan()
    total = 0
    while True:
        head = src.read(4)
        if not repeats and not head:
            return
        size, = U.unpack(head)
        if size > MAX_RECORD:
            raise ValueError("record")
        if not size:
            if repeats:
                break
            state = Scan()
            send(b"\0")
            continue
        data = take(size)
        if repeats:
            total += size
            if total > 16777216 or len(packets) >= 65536:
                raise ValueError("replay too large")
            packets.append(data)
        else:
            send(bytes([state.feed(data)]))
    send(b"R")
    while take(1) == b"G":
        value = 0
        for _ in range(repeats):
            state = Scan()
            for chunk in packets:
                value += state.feed(chunk)
        send(U.pack(value & 0xFFFFFFFF))


if __name__ == "__main__":
    run()
