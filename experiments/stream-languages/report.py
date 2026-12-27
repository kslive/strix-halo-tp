#!/usr/bin/env python3
"""Check the published numbers using only the standard library."""
from pathlib import Path
import json
import statistics as st
from math import isclose

HERE = Path(__file__).resolve().parent
LANGS = ("python", "cpp", "rust")
TASKS = ("py_cache","en_sky","ts_queue","ru_rail")


def check(ok, label):
    if not ok:
        raise ValueError(label)


def rate(rows):
    elapsed = sum(r["last_ns"] - r["first_ns"] for r in rows) / 1e9
    return sum(r["tokens"]-1 for r in rows) / elapsed


def analyze(d):
    rows, via = d["rows"], d["via"]
    check(len(rows)==16 and len(via)==4 and len(d["replay"])==4, "cardinality")
    check(all(0 < x["first_ns"] < x["last_ns"] and x["tokens"]==320
              and x["matched"] is True and x["bytes"]>0 and x["chunks"]>0
              for x in rows + via), "incomplete, changed or invalid stream")
    labels = ("direct", *LANGS)
    for r in range(4):
        for i,k in enumerate(TASKS):
            x = rows[4*r+i]
            check((x["task"],x["language"],x["round"])==(k,labels[(r+i)%4],r+1), "rotation")
    check([x["task"] for x in via]==list(TASKS), "frontend order")
    grouped = {l:[x for x in rows if x["language"]==l] for l in labels}
    paired = {x["task"]:x for x in grouped["direct"]}
    check({x["task"] for x in d["replay"]}==set(TASKS), "replay prompts")
    timings = {k:[] for k in LANGS}
    for v in d["replay"]:
        ref = paired[v["task"]]
        check((ref["bytes"],ref["chunks"])==(v["bytes"],v["packets"]), "wrong bytes")
        check(v["rounds"]==7 and v["repeats"]==32, "wrong sample count")
        for key in LANGS:
            times = v["elapsed_ns"][key]
            check(len(times)==7 and min(times)>0, "missing round")
            us = st.median(times) / (1000 * v["repeats"])
            check(isclose(us,v["us_per_stream"][key],abs_tol=.00051), "timings")
            timings[key].append(us)
    return ({k:rate(v) for k,v in grouped.items()} | {"api":rate(via)},
            {k:st.median(v) for k,v in timings.items()})


def main():
    data = json.loads((HERE / "results.json").read_text())
    check(len(data)==len({d["model"] for d in data})==4,"models")
    for d in data:
        rates, times = analyze(d)
        print(d["model"])
        print("    tok/s    "+"    ".join(f"{k} {v:.2f}" for k,v in rates.items()))
        print("    us per whole stream    "+"    ".join(f"{k} {v:.2f}" for k,v in times.items()))
        early = (times["python"]-times["cpp"])/1000
        print(f"    difference {early:.3f} ms per 320-token answer")
    print("80 live responses and 16 grouped replays verified")


if __name__=="__main__":
    main()
