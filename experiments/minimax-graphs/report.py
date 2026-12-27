"""Audit ten paired requests, decoded graph sizes and rebuild counts."""
import json
from pathlib import Path
from statistics import median
import sys

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE.parents[1] / "bench"))
from stream import FIXED


def require(ok, label):
    if not ok:
        raise ValueError(f"Bad measurement for {label}")


def rate(row):
    return (row["tokens"] - 1) / (row["last"] - row["first"])


def report(name, rows, ref):
    require([r["task"] for r in rows] == FIXED, "order")
    traced = name in ("shared", "per-width")
    require(all(r["tokens"] == 320 and r["last"] > r["first"] > 0 and
                0 <= r["accepted"] <= r["proposed"] and type(r["same"]) is bool for r in rows),
            "timing or draft")
    intervals = sum(r["tokens"] - 1 for r in rows)
    proposed = sum(r["proposed"] for r in rows)
    accepted = sum(r["accepted"] for r in rows)
    same = sum(r["same"] for r in rows)
    wins = sum(rate(r) > rate(b) for r, b in zip(rows, ref))
    seconds = sum(r["last"] - r["first"] for r in rows)
    info = ""
    if traced:
        for r in rows:
            require(set(r["widths"]) <= set("12345") and set(r["rebuilds"]) <= set("01"), "trace")
            require(len(r["widths"]) == len(r["rebuilds"]) == 319 - r["accepted"], "trace length")
        builds = sum(r["rebuilds"].count("1") for r in rows)
        steps = sum(len(r["widths"]) for r in rows)
        info = f"    rebuilt {builds}/{steps}"
    print(f"{name:10}    median {median(map(rate, rows)):.2f}    pooled {intervals/seconds:.2f}"
          f"    first {median(r['first'] for r in rows):.3f}s    accepted {accepted}/{proposed}"
          f"    matched original {same}/10    faster than shared {wins}/10{info}")
    return intervals/seconds


def main():
    data = json.loads((HERE / "runs.json").read_text())
    require(set(data) == {"original", "standard", "shared", "per-width"}, "modes")
    speeds = {name: report(name, data[name], data["shared"])
              for name in ("original", "shared", "per-width", "standard")}
    for a, b in zip(data["shared"], data["per-width"]):
        require(a["widths"] == b["widths"], "different verification paths")
        require((a["accepted"], a["proposed"]) == (b["accepted"], b["proposed"]), "different drafts")
    print(f"Per-width change from shared {100*(speeds['per-width']/speeds['shared']-1):+.2f}%")
    print(f"Per-width change from standard {100*(speeds['per-width']/speeds['standard']-1):+.2f}%")


if __name__ == "__main__":
    main()
