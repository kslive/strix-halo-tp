"""Compare the numerical results of a fresh two-host checkout against the original sample."""
import json
from pathlib import Path
import sys

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE.parents[1] / "bench"))
import stream
import spotcheck


def check(value, group):
    if not value:
        raise ValueError(f"Incomplete or inconsistent {group}")


def main():
    rerun = json.loads((HERE / "rebuild.json").read_text())
    reference = json.loads((HERE / "measurements.json").read_text())["passes"]["two"]
    for k in ("smoke", "speed", "quality"):
        warm = rerun[k][0]
        check(warm["task"] == "warm" and warm["valid"], k)
    control = [r for r in reference["rows"] if r["limit"] == 320]
    speed = rerun["speed"][1:]
    quality = rerun["quality"][1:]
    tasks = list(spotcheck.prompts())
    check([r["task"] for r in quality] == tasks + ["think_" + k for k in tasks], "quality order")
    check([r["task"] for r in speed] == stream.FIXED + stream.FIXED[::-1], "speed order")
    check(len(control) == len(speed), "sample count")
    for x, y in zip(speed, control):
        check(x["task"] == y["task"] and x["prompt"] == y["prompt"], "input")
        check(0 < x["first"] == x["visible"] < x["last"] <= x["seconds"], x["task"])
        check(abs(319 / (x["last"] - x["first"]) - x["rate"]) < .002, x["task"])
    a, b = stream.summary(control), stream.summary(speed)
    for k in ("median", "pooled", "ttft"):
        print(k, f"{a[k]:.5f} -> {b[k]:.5f} ({100*(b[k] / a[k] - 1):+.2f}%)")
    print("Matching character counts", sum(x["chars"] == y["chars"]
                                            for x, y in zip(speed, control)), "/", len(speed))
    passed = [r["valid"] for r in quality]
    print("Quality checks", sum(passed[:24]), sum(passed[24:]))
    print("Matching verdicts", sum(i == j for i, j in zip(passed, reference["standard"] + reference["thinking"])), "/", len(passed))
    print("Controls", {r["task"]: r["valid"] for r in rerun["smoke"][1:]})


if __name__ == "__main__":
    main()
