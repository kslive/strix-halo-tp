"""Compare two graph configurations with an identical DFlash decision trace."""
import csv
import json
from pathlib import Path
from statistics import median

HERE = Path(__file__).resolve().parent


def require(condition, label):
    if not condition:
        raise ValueError(f"Inconsistent measurements in {label}")


def stats(rows):
    for r in rows:
        require(r["tokens"] == 320 and r["reason_chars"] == 0 and r["chars"] > 0 and
                0 < r["first"] == r["visible"] < r["last"], r["task"])
        require(abs(r["rate"] - 319 / (r["last"] - r["first"])) < .0001, r["task"])
    return (median(r["rate"] for r in rows),
            sum(r["tokens"] - 1 for r in rows) / sum(r["last"] - r["first"] for r in rows),
            median(r["first"] for r in rows))


def main():
    data = json.loads((HERE / "runs.json").read_text())
    reference = json.loads((HERE.parents[1] / "models/qwen35-397b-a17b/measurements.json").read_text())
    ref = reference["passes"]["two"]["rows"][:10]
    a, b = data["shared"], data["separate"]
    require(len(a) == len(b) == len(ref) == 10, "requests")
    for x, y, z in zip(a, b, ref):
        require(x["task"] == y["task"] == z["task"], "order")
        require(all(x[k] == y[k] for k in ("prompt", "cache", "chars")), x["task"])
    for name, rows in (("fixed-3, first pass", ref), ("shared", a), ("per-width", b)):
        print(f"{name:22} median {stats(rows)[0]:.3f} pooled {stats(rows)[1]:.3f} "
              f"median first token {stats(rows)[2]:.3f}s")
    print(f"Median change {100 * (stats(b)[0]/stats(a)[0]-1):+.2f}% on the experimental policy")
    print(f"Per-width faster on {sum(x['rate'] < y['rate'] for x, y in zip(a, b))} of {len(a)} requests")
    with (HERE / "steps.csv").open(newline="") as src:
        steps = [{k: int(v) for k, v in row.items()} for row in csv.DictReader(src)]
    require(len(steps) == 1251, "step count")
    for n in range(1, 11):
        group = [s for s in steps if s["request"] == n]
        require(group and [s["step"] for s in group] == list(range(1, len(group)+1)), "steps")
        for r in group:
            require(0 <= r["accepted"] <= r["checked"] <= r["proposed"] <= 6, "widths")
            require(r is group[-1] or r["checked"] == r["proposed"], "truncation")
    changes = [r for p, r in zip(steps, steps[1:]) if
               r["request"] == p["request"] and r["checked"] != p["checked"]]
    for name in ("shared", "separate"):
        require(all(s[name+"_rebuilt"] in (0, 1) and s[name+"_verify_us"] > 0 and
                    s[name+"_draft_us"] > 0 for s in steps), name)
        print(name, "rebuilds", sum(s[name + "_rebuilt"] for s in steps),
              "of", len(steps), "total verification seconds",
              round(sum(s[name + "_verify_us"] for s in steps) / 1e6, 3))
    print("New width | transitions | median verification after a change, ms (shared / per-width)")
    for width in range(1, 7):
        sample = [s for s in changes if s["checked"] == width]
        print(width, len(sample), *(round(median(s[k+"_verify_us"] for s in sample)/1000, 3)
                                   for k in ("shared", "separate")))


if __name__ == "__main__":
    main()
