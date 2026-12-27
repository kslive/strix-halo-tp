"""Verify the shape-specific Q8 measurements. Reads numerical fields and equality flags."""
import json
from pathlib import Path
from statistics import median, harmonic_mean
import sys

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE.parents[1] / "bench"))
import stream
import spotcheck
from paired import check, matched, telemetry


def main():
    trials = json.loads((HERE / "runs.json").read_text())
    seen = set()
    ref = trials[0]
    controls = {t["round"]: t for t in trials if t["mode"] == 0}
    check((ref["mode"], ref["round"]) == (0, 1), "reference")
    for run in trials:
        key = (run["mode"], run["round"])
        check(key not in seen and key[0] in (0, 10, 11, 12) and key[1] in range(1, 27), key)
        seen.add(key)
        speed = run["speed"]
        check([r["task"] for r in speed] == stream.FIXED + stream.FIXED[::-1], "speed order")
        for r in speed:
            check(r["tokens"] == 320 and r["chars"] > 0, "tokens")
            check(0 < r["first"] < r["last"] <= r["seconds"], "times")
            check(abs(319/(r["last"]-r["first"])-r["rate"]) < .002, "decode")
        groups = [speed]
        verdict = ""
        if "quality" in run:
            smoke = run["smoke"]
            check([r["task"] for r in smoke] == list(stream.P["test"]), "smoke")
            cases = list(spotcheck.prompts())
            tests = run["quality"]
            check([r["task"] for r in tests] == cases + ["think_" + k for k in cases], "quality")
            check(all(type(r["passed"]) is bool for r in smoke + tests), "verdict")
            part = [sum(r["passed"] for r in s) for s in (smoke, tests[:24], tests[24:])]
            groups += [smoke, tests]
            verdict = f"    smoke {part[0]}/4, direct {part[1]}/24, thinking {part[2]}/24"
        warm = run["warm"]
        check(set(warm) == ({"speed"} if len(groups) == 1 else {"speed","smoke","quality"}), "warm")
        eq = [r["same"] for rows in groups for r in rows] + list(warm.values())
        check(all(type(v) is bool for v in eq), "digest flags")
        if key == (0, 1):
            check(all(eq), "self comparison")
        check(run["round"] in controls, "missing control")
        base = controls[run["round"]]
        win = sum(v["rate"] > u["rate"] for u, v in zip(base["speed"], speed))
        rates = [r["rate"] for r in speed]
        t = 1000*median(r["first"] for r in speed)
        code = [r["rate"] for r in speed if r["task"].split("_")[0] in ("py", "go", "ts", "rust")]
        prose = [r["rate"] for r in speed if r["task"].startswith(("en_", "ru_"))]
        check((len(code), len(prose)) == (8, 12), "groups")
        print(f"mode {key[0]}, run {key[1]}    median {median(rates):.2f}    "
              f"pooled {harmonic_mean(rates):.2f}    first {t:.1f} ms    "
              f"wins {win}/20    same {sum(eq)}/{len(eq)}{verdict}")

        print(f"    code {harmonic_mean(code):.2f}    prose {harmonic_mean(prose):.2f}    "
              f"max {max(rates):.2f}")

    check({(i, 1) for i in (0, 10, 11, 12)} <= seen, "incomplete Q8 experiment")
    matched(trials)
    telemetry(trials)


if __name__ == "__main__":
    main()
