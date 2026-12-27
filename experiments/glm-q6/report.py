"""Verify the paired GLM-5.3 Flash Q6_K measurements. Reads numerical fields and equality flags."""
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
        check(key not in seen and key[0] in range(4) and key[1] in range(1, 27), key)
        seen.add(key)
        layouts = run["layouts"]
        check(len(layouts) == 2, "rank count")
        check(layouts[0] == layouts[1], "different rank markers")
        observed = {(row[1], row[2]) for row in layouts[0]}
        one = {(2048, 4096), (4096, 4096), (4096, 6144)}
        two = {(4096, 2048), (8192, 2048)}
        check(observed == [set(), one | two, one, two][key[0]], "shape coverage")
        for events in layouts:
            check(len(events) == len(observed), "unique layouts")
            for mode, width, rows, tokens in events:
                check(mode == key[0] and tokens in (2, 3, 4, 6), "batch")
                check((rows == 4096 and width in (2048, 4096, 8192, 12288)) or
                      (rows == 2048 and width in (4096, 8192)) or
                      (rows == 6144 and width == 4096), "layout")
                paired = rows == 2048 or width == 12288
                check(mode == 1 or (mode == 3 if paired else mode == 2), "selected family")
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
        check(run["round"] in controls, "missing control")
        base = controls[run["round"]]
        win = sum(v["rate"] > u["rate"] for u, v in zip(base["speed"], speed))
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
        print(f"    draft {draft/1000000:.3f}s    verify {verify/1000000:.3f}s    "
              f"finish {finish/1000000:.3f}s")
        print(f"    code {harmonic_mean(code):.2f}    prose {harmonic_mean(prose):.2f}    "
              f"max {max(rates):.2f}    steps {count}    kept/step {kept/count:.3f}    "
              f"verifier {100*verify/(draft+verify+finish):.2f}%")
    check({(i, 1) for i in range(4)} <= seen, "incomplete Q6 sweep")
    matched(trials)
    telemetry(trials)


if __name__ == "__main__":
    main()
