"""Compare host-side framing on real responses, separately from model decoding."""
from pathlib import Path
import argparse
import contextlib
import hashlib
import http.client
import json
import statistics
import sys
import time

from driver import LANG, Worker, Scan, check, replay, verify
sys.path.insert(0,str(Path(__file__).resolve().parents[2] / "bench"))
import stream

TASKS = ["py_cache", "en_sky", "ts_queue", "ru_rail"]


def measure(port, model, family, task, worker=None):
    """Time full HTTP reads. Parse the captured bytes after the timed part."""
    if worker:
        check(worker.feed(b"") == 0, "new response")
    body = stream.request(model, family, task)
    payload = json.dumps(body).encode()
    conn = http.client.HTTPConnection("127.0.0.1",port,timeout=840)
    packets, ends, flags = [], [], []
    total = 0
    start = time.perf_counter_ns()
    try:
        conn.request("POST","/v1/chat/completions",payload,{"Content-Type":"application/json"})
        response = conn.getresponse()
        check(response.status == 200, "HTTP status " + str(response.status))
        while True:
            data = response.read1(65536)
            if not data:
                break
            if worker:
                flags.append(worker.feed(data))
            ends.append(time.perf_counter_ns()-start)
            packets.append(data)
            total += len(data)
            check(len(packets)<=65536 and total<=16777216, "stream too long")
    finally:
        conn.close()
    oracle = Scan()
    expected = [oracle.feed(p) for p in packets]
    check(oracle.done and (not worker or flags == expected), "marker sequence")
    part = b""
    words = []
    first = last = count = None
    finished = False
    for data, when in zip(packets, ends):
        lines = (part+data).split(b"\n")
        part = lines.pop()
        for line in lines:
            if not line.startswith(b"data:"):
                continue
            content = line[5:].strip()
            if content == b"[DONE]":
                finished = True
                continue
            x = json.loads(content)
            check(not x.get("error"), "SSE error")
            if x.get("usage"):
                count = x["usage"]["completion_tokens"]
            for c in x.get("choices") or ():
                check(c.get("index",0)==0, "multiple choices")
                d = c.get("delta") or {}
                check(not any(d.get(k) for k in ("reasoning","reasoning_content","tool_calls")), "non-text output")
                if d.get("content"):
                    words.append(d["content"])
                    last = when
                    first = first or when
    check(count and finished and first, "empty stream")
    if task!="warm":
        check(count==320 and last>first, "length")
    digest = hashlib.sha256("".join(words).encode()).digest()
    row = dict(task=task, tokens=count, chunks=len(packets), bytes=total,
               first_ns=first, last_ns=last)
    return row, digest, packets


def live(port, model, family, languages, *, guard=lambda:None, update=lambda x:None, tasks=None, on_reference=lambda task,digest:None):
    # For every prompt, rotate a no-worker baseline and the same three or four subprocesses.
    labels = ["direct"] + languages
    n = len(labels)
    tasks = tasks or TASKS[:]
    while len(tasks)<n:
        tasks.append(next(k for k in stream.FIXED if k not in tasks))
    check(len(tasks)%n==0 and len(set(labels))==n, "incomplete block")
    guard()
    measure(port,model,family,"warm")
    data = {"rows":[], "replay":[]}
    refs, streams, hashes = {}, {}, []
    with contextlib.ExitStack() as stack:
        workers = {k:stack.enter_context(contextlib.closing(Worker(k))) for k in languages}
        for worker in workers.values():
            check(worker.feed(b"") == 0,"startup")
        for r in range(n):
            for i,task in enumerate(tasks):
                lang = labels[(i+r)%n]
                guard()
                row, digest, packets = measure(port,model,family,task,workers.get(lang))
                hashes.append(digest)
                if lang == "direct":
                    streams[task] = packets
                    refs[task] = digest
                    on_reference(task,digest)
                data["rows"].append(dict(row,language=lang,round=r+1,matched=None))
                update(data)
    for row,h in zip(data['rows'], hashes):
        row['matched'] = h == refs[row['task']]
    for task in tasks:
        guard()
        sample = replay(streams[task],languages,rounds=7,repeats=32)
        data["replay"].append(dict(sample,task=task))
        update(data)
    return data


def summary(data):
    for name in dict.fromkeys(r["language"] for r in data["rows"]):
        rows = [r for r in data["rows"] if r["language"] == name]
        duration = sum(r["last_ns"]-r["first_ns"] for r in rows) / 1e9
        speed = sum(r["tokens"]-1 for r in rows) / duration
        cpu = [v["us_per_stream"][name] for v in data["replay"] if name in v["us_per_stream"]]
        print(name,len(rows),round(speed,3),"tok/s",sum(r["matched"] for r in rows),"matches",
              round(statistics.median(cpu),2) if cpu else "-", "us / replay")


if __name__ == "__main__":
    p = argparse.ArgumentParser()
    p.add_argument("--model",required=True)
    p.add_argument("--port",default=8080,type=int)
    p.add_argument("--family",choices=["qwen","glm"],required=True)
    p.add_argument("--languages",nargs="+",choices=list(LANG),default=["python","cpp","rust"])
    p.add_argument("--out",type=Path,required=True)
    args = p.parse_args()
    check(not args.out.exists(), "choose a new output file")
    print(verify(args.languages))
    d = live(args.port,args.model,args.family,args.languages)
    with args.out.open("x") as f:
        json.dump(d,f,indent=2)
    summary(d)
