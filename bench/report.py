#!/usr/bin/env python3
"""Recompute the headline figures from the public, synthetic test runs."""
import argparse
import hashlib
import json
from pathlib import Path
from stream import FIXED, summary

ROOT = Path(__file__).resolve().parents[1]


def require(ok, msg):
    if not ok:
        raise ValueError(msg)


def report(check=False):
    page = (ROOT / 'README.md').read_text()
    results = []
    for path in sorted(ROOT.glob("models/*/measurements.json")):
        data = json.loads(path.read_text())
        slug = path.parent.name
        scores = {}
        for hardware, case in data["passes"].items():
            timed = [r for r in case["rows"] if r["limit"] == 320]
            order = FIXED[::-1] if data["engine"] == "muse" else FIXED + FIXED[::-1]
            require([r["task"] for r in timed] == order, f"{slug} wrong order")
            for r in timed:
                dt = r["last"] - r["first"]
                require(0 < r["first"] <= r["visible"] <= r["last"] <= r["seconds"],
                        f"{slug} invalid stream timestamps")
                require(abs(319/dt - r["rate"]) < 0.02, f"{slug} decode rate mismatch")
            for key in ["standard", "thinking"]:
                group = case[key]
                require(len(group) == 24 and all(type(i) is bool for i in group),
                        f"{slug} invalid quality set")
            scores[hardware] = summary(timed)
        earlier_file = path.parent / "earlier-pair.json"
        if check and earlier_file.exists():
            earlier = json.loads(earlier_file.read_text())
            prev = earlier["earlier"]
            now = [r for r in data["passes"]["two"]["rows"] if r["limit"] == 320]
            require(earlier["stations"] == 2 and earlier["context"] == data["context"],
                    "earlier pair configuration")
            require(len(prev) == len(now) == 20, "pair sample count")
            for x, y in zip(prev, now):
                require(x["task"] == y["task"] and x["prompt"] == y["prompt"]
                        and x["tokens"] == y["tokens"] == 320, "paired prompt mismatch")
                require(abs(319/(x["last"]-x["first"]) - x["rate"]) < .02,
                        "earlier pair decode rate mismatch")
                require(x["rate"] < y["rate"], "revisit improved-response claim")
            a, b = summary(prev)["median"], scores["two"]["median"]
            claim = f"{a:.2f} to {b:.2f} tok/s (+{100*(b/a-1):.2f}%)"
            require(claim in page, "earlier pair speedup")
        one = scores.get("one")
        two = scores["two"]
        speed = one["median"] if one else None
        gain = f"+{100*(two['median']/speed-1):.2f}%" if one else "—"
        short = f"{speed:.2f}" if one else "—"
        result = (f"| [{data['name']}](models/{slug}/) | {data['quant']} | "
                  f"{'1M' if data['context'] == 1048576 else '256K'} | {short} | "
                  f"**{two['median']:.2f}** | {gain} | {round(two['ttft']*1000)} ms |")
        if check:
            require(result in page, f"stale README for {slug}")
            long = data["near_limit"]
            require(long["prompt"]+long["completion"] <= data["context"], f"{slug} context")
            quality = data["passes"]["two"]
            require((f"| [{data['name']}](models/{slug}/) · {data['quant']} | "
                     f"{long['prompt']:,} | {long['decode_tps']:.2f} | "
                     f"{sum(quality['standard'])}/24 | {sum(quality['thinking'])}/24 |") in page,
                    f"stale quality data for {slug}")
        results.append((two["median"], result))
    require(results, "no measured profiles found")
    pilot = ROOT / "models/minimax-m31-flash"
    trial = json.loads((pilot / "target.json").read_text())
    samples = [dict(r["dspark"], task=r["task"]) for r in trial["pairs"]]
    require([r["task"] for r in samples] == FIXED + FIXED[::-1], "MiniMax speed order")
    ds = summary(samples)
    result = (f"| [MiniMax M3.1 Flash · pilot](models/{pilot.name}/) | UD-IQ3_S | 1,000,000 | "
              f"— | **{ds['median']:.2f}** | — | {round(ds['ttft']*1000):,} ms |")
    if check:
        require(page.count(result) == 1, "stale README for MiniMax")
        require(f"{ds['median']:.2f}" in (ROOT / 'assets/throughput.svg').read_text(), "MiniMax graph")
    results.append((ds["median"], result))
    if check:
        for name, engine in json.loads((ROOT / "engines/lock.json").read_text()).items():
            content = (ROOT / engine["patch"]).read_bytes()
            require(hashlib.sha256(content).hexdigest() == engine["sha256"], name)
    return [s for _, s in sorted(results, reverse=True)]


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("--check", action="store_true", help="compare README and verify patch digests")
    print("\n".join(report(cli.parse_args().check)))
