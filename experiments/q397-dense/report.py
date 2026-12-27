"""Recompute the two-station Qwen3.5-397B experiment from the recorded data."""
import json
from pathlib import Path
from statistics import median
import sys

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE.parents[1] / "bench"))
import stream


def check(ok, label):
    if not ok:
        raise ValueError(f"Bad measurement for {label}")


def pooled(rows):
    return sum(r["tokens"]-1 for r in rows) / sum(r["last"]-r["first"] for r in rows)


def paired(run, ref, size, full):
    rows = run["speed"]
    checks = run["checks"]
    base = ref["speed"]
    trial = run["overlay"]
    scope = run["scope"]
    check(trial in ("reference", "q5_0", "q4_0") and scope in ("all", "mixed", "mixer"), "format")
    check(scope == "all" or trial != "reference", "scope")
    check(len(rows) == size and [x["task"] for x in rows] == stream.q397_tasks()[:size], "order")
    for row in rows:
        check(row["tokens"] == 320 and 0 < row["first"] < row["last"] <= row["seconds"], "times")
        check(abs(row["rate"] - 319 / (row["last"] - row["first"])) < .002, "decode")
        check(type(row["accepted"]) is int and type(row["generated"]) is int, "counts")
        check(0 <= row["accepted"] <= min(row["generated"], 320) and 0 < row["generated"] <= 960, "draft")
    for row in rows + checks:
        check(type(row["same"]) is bool and (run is not ref or row["same"]), "equality")
    check([x["task"] for x in checks] == (stream.q397_tasks()[20:] if full else []), "checks")
    for x in checks:
        check(type(x["passed"]) is bool and type(x["tokens"]) is int and x["tokens"] > 0, "verdict")
    rate = pooled(rows)
    delta = rate / pooled(base) - 1
    wins = sum(r["rate"] > b["rate"] for r, b in zip(rows, base))
    same = sum(r["same"] for r in rows)
    first = median(r["first"] for r in rows)
    pace = median(r["rate"] for r in rows)
    accepted = sum(r["accepted"] for r in rows)
    proposed = sum(r["generated"] for r in rows)
    print(f"{trial:>9} {scope:>5}  median {pace:.2f}  pooled {rate:.2f} ({delta:+.2%})"
          f"  TTFT {first*1000:.1f} ms  faster {wins}/{size}  match {same}/{size}"
          f"  draft {accepted}/{proposed} ({accepted/proposed:.2%})")
    if full:
        totals = []
        for name, a, b in [("controls", 0, 7), ("standard", 7, 31), ("thinking", 31, 55)]:
            group = checks[a:b]
            totals.append(f"{name} {sum(x['passed'] for x in group)}/{len(group)}")
        changes = [("+" if r["passed"] else "-") + r["task"]
                   for r, c in zip(checks, ref["checks"]) if r["passed"] != c["passed"]]
        print(" " * 16, "   ".join(totals), "  verdict changes", ", ".join(changes) or "none")
    for i, (x, y) in enumerate(zip(rows, base), 1):
        print(f"  {i:>2}  {x['task']:12}  {x['rate']:>6.2f}  {x['rate']/y['rate']-1:+7.2%}"
              f"  accepted {x['accepted']:>3}/{x['generated']:>3}  match {x['same']}")


def main():
    data = json.loads((HERE / "runs.json").read_text())
    check(list(data) == ["screen", "repeat"], "rounds")
    for key, runs in data.items():
        full = key == "repeat"
        check([r["overlay"] for r in runs] == ["reference", "q5_0", "q4_0"], "runs")
        print(key)
        for run in runs:
            check(run["scope"] == "all", "scope")
            paired(run, runs[0], 20 if full else 10, full)
    sizes = json.loads((HERE / "precision.json").read_text())
    parts = sizes["tensors"]
    check(len(parts) == len({x["name"] for x in parts}) == 10, "matrix families")
    check(sum(x["bytes"] for x in parts) == 8088453120, "matrix bytes")
    check(all(0 < x["q5_0_rms"] < x["q4_0_rms"] < .2 for x in parts), "conversion errors")
    keys = set()
    for x in sizes["overlays"]:
        row = (x["type"], x["scope"])
        check(row not in keys, "duplicate format")
        keys.add(row)
        before = {"all": 8088453120, "mixed": 4335 << 20, "mixer": 3060 << 20}[x["scope"]]
        saved = before // 34 * {"q4_0": 16, "q5_0": 12}[x["type"]]
        check(x["bytes"] + saved == sizes["base"] and x["saved"] == saved, "loaded size")
    check(len(keys) == 6, "format count")


if __name__ == "__main__":
    main()
