"""Verify the paired GLM-5.3 Flash speculative decoding measurements. Reads numerical fields and equality flags."""
import json
from pathlib import Path
from statistics import median, harmonic_mean
import sys

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE.parents[1] / "bench"))
import stream
import spotcheck


def check(ok, label):
    if not ok:
        raise ValueError(f"Bad measurement for {label}")


def matched(trials):
    """Report each repeat against its own reference and account for repeated prompts."""
    clocks = {r["round"]: r for r in trials if r["mode"] == 0}
    by_mode = {}
    for trial in trials:
        control = clocks[trial["round"]]
        if trial["mode"] == 0:
            continue
        a, b = control["speed"], trial["speed"]
        paired = list(zip(a, b))
        faster = sum(y["rate"] > x["rate"] for x, y in paired)
        by_task = {}
        for x, y in paired:
            row = by_task.setdefault(x["task"], [0.0, 0.0])
            row[0] += 319 / x["rate"]
            row[1] += 319 / y["rate"]
        wins = sum(m > n for m, n in by_task.values())
        check(len(by_task) == 10, "prompt pairs")
        baseline = sum(m for m, n in by_task.values())
        variant = sum(n for m, n in by_task.values())
        pct = 100 * (baseline / variant - 1)
        key = trial["mode"]
        by_mode.setdefault(key, []).append((baseline, variant))
        print(f"mode {key} round {trial['round']}    {pct:+.2f}%    "
              f"wins {faster}/20 requests, {wins}/10 prompt pairs")
        if "quality" in trial:
            changed = [(x["task"], x["passed"], y["passed"])
                       for group in ("smoke", "quality")
                       for x, y in zip(control[group], trial[group]) if x["passed"] != y["passed"]]
            print("    lost", [k for k, old, new in changed if old])
            print("    gained", [k for k, old, new in changed if new])
    for key, pairs in by_mode.items():
        if len(pairs) > 1:
            base, trial = (sum(times) for times in zip(*pairs))
            tokens = len(pairs) * 20 * 319
            print(f"mode {key} combined    {tokens/base:.2f} to {tokens/trial:.2f}    "
                  f"{100 * (base/trial - 1):+.2f}% across {len(pairs)} matched rounds")


def main():
    trials = json.loads((HERE / "runs.json").read_text())
    calibration = json.loads((HERE / "calibration.json").read_text())
    check(sum(r[1] for r in calibration["steps"]) == 3517, "calibration timings")
    check([sum(r[0] for r in rows if r) for rows in calibration["bins"]] == [3375, 2590, 643],
          "calibration probabilities")
    seen = set()
    ref = trials[0]
    check((ref["mode"], ref["round"]) == (0, 1), "reference")
    for run in trials:
        key = (run["mode"], run["round"])
        check(key not in seen and key[0] in range(6) and key[1] in range(1, 27), key)
        seen.add(key)
        timing = run["timing"]
        steps = timing["steps"]
        check([s[0] for s in steps] == sorted(set(s[0] for s in steps)), "step widths")
        for width, n, kept, draft, verify, finish, delay in steps:
            check(all(type(x) is int for x in (width, n, kept, draft, verify, finish)), "timing")
            check(1 <= width <= 8 and n > 0 and n <= kept <= width*n, "counts")
            check(min(draft, verify, finish) >= 0 and 0 < delay <= draft + verify + finish, "costs")
        count, kept, draft, verify, finish = (sum(x[i] for x in steps) for i in range(1, 6))
        check(0 < timing["tuned"] <= count, "tuned")
        check(6300 <= kept <= 6500, "engine counter window")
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
        win = sum(v["rate"] > u["rate"] for u, v in zip(ref["speed"], speed))
        rates = [r["rate"] for r in speed]
        t = 1000*median(r["first"] for r in speed)
        code = [r["rate"] for r in speed if r["task"].split("_")[0] in ("py", "go", "ts", "rust")]
        prose = [r["rate"] for r in speed if r["task"].startswith(("en_", "ru_"))]
        check((len(code), len(prose)) == (8, 12), "groups")
        if "quality" in run:
            diff = sum(a["passed"] != b["passed"] for k in ("smoke", "quality")
                       for a, b in zip(run[k], ref[k]))
            verdict += f"    changed checks {diff}/52"
        print(f"mode {key[0]}, run {key[1]}    median {median(rates):.2f}    "
              f"pooled {harmonic_mean(rates):.2f}    first {t:.1f} ms    "
              f"wins {win}/20    same {sum(eq)}/{len(eq)}{verdict}")
        print(f"    code {harmonic_mean(code):.2f}    prose {harmonic_mean(prose):.2f}    "
              f"max {max(rates):.2f}    steps {count}    kept/step {kept/count:.3f}    "
              f"verifier {100*verify/(draft+verify+finish):.2f}%")
    check({(i, 1) for i in range(6)} <= seen, "incomplete policy sweep")
    matched(trials)


if __name__ == "__main__":
    main()
