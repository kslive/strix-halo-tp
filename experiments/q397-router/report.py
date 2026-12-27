"""Recompute the Qwen3.5-397B router and drafter experiments from the recorded data."""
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
    print(f"{run['router']:4} {run['draft']:6} {trial:>9} {scope:>5}  median {pace:.2f}  pooled {rate:.2f} ({delta:+.2%})"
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
    check(list(data) in (["screen"], ["screen", "repeat"]), "rounds")
    for key, runs in data.items():
        full = key == "repeat"
        kinds = [(r["router"], r["draft"], r["overlay"], r["scope"]) for r in runs]
        check(len(kinds) == len(set(kinds)), "unique runs")
        check(kinds[0] == ("f32", "q4_k_m", "reference", "all"), "control")
        for r in runs:
            check(r["router"] in ("f32", "bf16") and r["draft"] in ("q4_k_m", "q8_0"), "variant")
            check(r["overlay"] == "reference" or r["router"] == "bf16" or r["draft"] == "q8_0", "overlay")
            paired(r, runs[0], 20 if full else 10, full)
        if not full:
            check(set(kinds) >= {(r, d, "reference", "all")
                                for r in ("f32", "bf16") for d in ("q4_k_m", "q8_0")}, "screen")
            a, b, c, d = [pooled(runs[kinds.index((router, draft, "reference", "all"))]["speed"])
                          for router in ("f32", "bf16") for draft in ("q4_k_m", "q8_0")]
            print(f"Q8_0 drafter with F32 {b/a-1:+.2%}, with BF16 {d/c-1:+.2%}")
            print(f"BF16 router with Q4_K_M {c/a-1:+.2%}, with Q8_0 {d/b-1:+.2%}")


if __name__ == "__main__":
    main()
