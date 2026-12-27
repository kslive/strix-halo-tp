"""Replay each HTTP body segment in a persistent worker. No server or model required."""
from pathlib import Path
import argparse
import contextlib
import json
import random
import statistics
import struct
import subprocess
import sys
import time

from worker import Scan, U

HERE = Path(__file__).resolve().parent
LANG = {"python": [sys.executable, "-BS", str(HERE / "worker.py")],
        "cpp": [str(HERE / "scan-cpp")], "rust": [str(HERE / "scan-rust")]}


def check(condition, label):
    if not condition:
        raise ValueError(label)


class Worker:
    def __init__(self, language, repeats=0):
        self.lang = language
        self.proc = subprocess.Popen(LANG[language], stdin=subprocess.PIPE, stdout=subprocess.PIPE)
        self.w, self.r = self.proc.stdin, self.proc.stdout
        self.w.write(U.pack(repeats))
        self.replay = repeats != 0

    def close(self):
        try:
            if self.replay and self.proc.poll() is None:
                self.w.write(b"Q")
            self.w.close()
        finally:
            self.r.close()
            try:
                code = self.proc.wait(timeout=3)
            except subprocess.TimeoutExpired:
                self.proc.kill()
                self.proc.wait()
                raise
            check(code == 0, self.lang + " exited " + str(code))

    def feed(self, chunk):
        self.w.write(U.pack(len(chunk)) + chunk)
        if not self.replay or not chunk:
            self.w.flush()
            v = self.r.read(1)
            check(len(v) == 1, self.lang + " closed early")
            return v[0]

    def elapsed(self, expected):
        before = time.perf_counter_ns()
        self.w.write(b"G")
        self.w.flush()
        result = self.r.read(4)
        after = time.perf_counter_ns()
        check(result == U.pack(expected & 0xFFFFFFFF), self.lang + " replay checksum")
        return after - before


def fixture(count=320):
    def item(i):
        d = {"id":"bench", "object":"chat.completion.chunk","created":1,
             "model":"offline", "choices":[{"index":0,"delta":{"content":str(i)+" こんにちは"},
                            "finish_reason":None}]}
        return b"data: " + json.dumps(d, ensure_ascii=False).encode() + b"\n\n"
    return [item(i) for i in range(count)] + [b"data: [DONE]\n\n"]


def fragmented(payload, seed, width=512):
    gen = random.Random(seed)
    start = 0
    while start < len(payload):
        end = start + gen.randint(1, width)
        yield payload[start:end]
        start = end


def cases():
    line = b': ping\n\ndata: {"text":"[DONE]"}\n\nxdata: [DONE]\r\n\r\ndata:\t [DONE] \t\r\n\r\n'
    for i in range(1,len(line)):
        yield [line[:i], line[i:]]
    yield [bytes([x]) for x in line]
    yield [b"!" * 65536, b"\n", b"data: [DONE]\n", b"\n"]
    yield [b"data: [DONE]x\n\ndata: [DONE]"]
    yield [b"\n" * 32767, b"\r", b"\n", b"\n\n\n"]
    for i in range(20):
        yield list(fragmented(b"".join(fixture(4)),i,9 + i * 7))


def verify(languages):
    records = streams = 0
    with contextlib.ExitStack() as stack:
        workers = [stack.enter_context(contextlib.closing(Worker(x))) for x in languages]
        for packets in cases():
            streams += 1
            oracle = Scan()
            for w in workers:
                check(w.feed(b"") == 0, "fresh state")
            for part in packets:
                expected = oracle.feed(part)
                records += 1
                for w in workers:
                    check(w.feed(part) == expected, (w.lang,streams,records))
        check(Scan().feed(b"data: [DONE]\n\n") == 7, "terminal marker")
        check(Scan().feed(b"data: [DONE]x\n\n") == 5, "invalid terminator")
        check(Scan().feed(b'data: {"content":"[DONE]"}\r\n\r\n') == 5, "JSON string")
    return {"streams":streams, "frames":records}


def replay(packets,languages,rounds=9,repeats=32,seed=93):
    check(1 <= len(packets) <= 65536 and all(0<len(p)<=65536 for p in packets), "input bounds")
    size = sum(map(len,packets))
    check(size <= 16777216 and 1 <= repeats <= 10000 and 3<=rounds<=100, "limits")
    oracle = Scan()
    signature = sum(oracle.feed(p) for p in packets)
    check(oracle.done, "missing terminator")
    result = {}
    with contextlib.ExitStack() as stack:
        workers = []
        for lang in languages:
            w = stack.enter_context(contextlib.closing(Worker(lang,repeats)))
            workers.append(w)
            result[lang] = []
            for part in packets:
                w.feed(part)
            check(w.feed(b"") == ord("R"),"replay ready")
            w.elapsed(signature * repeats)
        rng = random.Random(seed)
        for _ in range(rounds):
            rng.shuffle(workers)
            for w in workers:
                result[w.lang].append(w.elapsed(signature * repeats))
    return {"bytes":size, "packets":len(packets), "rounds":rounds, "repeats":repeats,
            "elapsed_ns":result,
            "us_per_stream":{k:round(statistics.median(v) / repeats / 1000,3) for k,v in result.items()}}


if __name__ == "__main__":
    p = argparse.ArgumentParser()
    p.add_argument("--languages", nargs="+", choices=list(LANG), default=["python","cpp","rust"])
    args = p.parse_args()
    print(json.dumps({"checks":verify(args.languages),"synthetic":replay(fixture(),args.languages)},indent=2))
