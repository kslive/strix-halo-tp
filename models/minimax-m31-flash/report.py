"""Recompute the MiniMax budget comparison from numerical measurements only."""
import json
from pathlib import Path
from statistics import median
import sys

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / 'bench'))
import stream
import spotcheck


def check(value, label):
    if not value:
        raise ValueError(f"Invalid record(s) for {label}")


def target_comparison():
    from statistics import harmonic_mean
    here = Path(__file__).resolve().parent
    data = json.loads((here / "target.json").read_text())
    rows = data["pairs"]
    ds = stream.summary([r["dspark"] for r in rows])
    stream.summary([r["target"] for r in rows])
    earlier = json.loads((here / "drafts.json").read_text())["dspark"]["speed"]
    check([r["task"] for r in rows] == [r["task"] for r in earlier], "two DSpark runs")
    check(all(r["same_dspark_text_as_first_run"] is True for r in rows), "DSpark digest comparison")
    check(all(r["dspark"]["chars"] == s["chars"] for r, s in zip(rows, earlier)), "DSpark lengths")
    print(f"DSpark repeat for the main table    median {ds['median']:.2f}    "
          f"pooled {ds['pooled']:.2f}    first token {1000*ds['ttft']:.1f} ms")
    check([r["task"] for r in rows] == stream.FIXED + stream.FIXED[::-1], "matched tasks")
    check(data["settings"] == dict(context=1000000, max_tokens=320, reasoning_budget=0,
                                  reasoning_effort="low", k="q4_0", v="q4_0", dspark_max=2), "settings")
    for key in ("target", "dspark"):
        for pair in rows:
            r = pair[key]
            check(0 < pair["prompt"] < 1000 and type(pair["same_digest"]) is bool, "input")
            check(r["tokens"] == 320 and r["reason_chars"] == 0 and r["chars"] > 0, "output")
            check(0 < r["first"] < r["last"] <= r["seconds"], "times")
            check(abs(319 / (r["last"] - r["first"]) - r["rate"]) < .0001, "speed")
            if key == "dspark":
                check(0 <= r["accepted"] <= r["proposed"] and r["accepted"] < 320, "draft")
        power = data["telemetry"][key]
        total = sum(pair[key]["seconds"] for pair in rows)
        check(len(power) == 2 and all(3 < a["samples"]/total < 5 and 0 < a["watts_apu"] < 225
                                      for a in power), "power")
        joules = total * sum(a["watts_apu"] for a in power) / 6400
        print(f'{key} median {median(p[key]["rate"] for p in rows):.2f}, '
              f'TTFT {median(p[key]["first"] for p in rows):.3f} s, '
              f'total {total:.1f} s, {joules:.2f} J/token')
    code = {"py_cache", "go_pool", "rust_csv", "ts_queue"}
    text = {"en_sky", "en_shop", "en_city", "ru_rail", "en_clock", "ru_weather"}
    check(code | text == set(stream.FIXED), "categories")
    tests = data["dspark_checks"]
    check(len(tests) == 48, "repeat controls")
    for start, prefix, budget in [(0, "", 0), (24, "think_", 128)]:
        group = tests[start:start+24]
        check([r["task"] for r in group] == [prefix + k for k in spotcheck.prompts()], "tasks")
        check(all(r["requested_budget"] == budget and type(r["valid"]) is bool and
                  r["tokens"] > 0 and 0 < r["visible"] <= r["seconds"] for r in group), "responses")
        print(f"DSpark repeat at budget {budget} passed {sum(r['valid'] for r in group)}/24")
    print("Matching output digests", sum(p["same_digest"] for p in rows), "of", len(rows))
    for label, cases in (("Code", code), ("Prose", text), ("All", code | text)):
        selected = [r for r in rows if r["task"] in cases]
        x, y = [harmonic_mean(r[k]["rate"] for r in selected) for k in ("target", "dspark")]
        ok, n = [sum(r["dspark"][k] for r in selected) for k in ("accepted", "proposed")]
        wins = sum(r["target"]["rate"] < r["dspark"]["rate"] for r in selected)
        print(f"{label} pooled {x:.2f} to {y:.2f} ({100*(y/x-1):+.2f}%), "
              f"accepted {ok}/{n} ({100*ok/n:.2f}%), faster {wins}/{len(selected)}")


def draft_comparison():
    from statistics import harmonic_mean
    here = Path(__file__).resolve().parent
    data = json.loads((here / "drafts.json").read_text())
    page = (here / "README.md").read_text()
    speed = {}
    power = {}
    cases = ["calc", "tool", "schema", "ctx_620"] + list(spotcheck.prompts())
    outcomes = []
    for key, name, n in [("dspark", "DSpark Q8_0", 2), ("dflash2", "DFlash2 BF16", 4)]:
        run = data[key]
        check(run["draft"] == "draft-" + key and run["proposals"] == n, "draft")
        rows = run["speed"]
        check([r["task"] for r in rows] == stream.FIXED + stream.FIXED[::-1], "speed prompts")
        for r in rows:
            check(r["tokens"] == r["n"] == 320 and r["finish"] == "length", r["task"])
            check(r["first"] == r["visible"] and 0 < r["first"] < r["last"] <= r["seconds"], r["task"])
            check(r["reason_chars"] == 0 and r["chars"] > 0, r["task"])
            check(abs(319 / (r["last"] - r["first"]) - r["rate"]) < .0001, r["task"])
        tests = run["checks"]
        check([r["task"] for r in tests] == cases, "ordered controls")
        check(all(type(r["valid"]) is bool and r["reason_chars"] == 0 and
                  0 < r["tokens"] <= r["limit"] for r in tests), "checks")
        outcomes.append([r["valid"] for r in tests])
        seconds = sum(r["seconds"] for r in rows)
        tele = run["telemetry"]
        check(len(tele["sensors"]) == len(tele["usb4_bytes"]) == 2, "two nodes and two rails")
        check(all(2.8 < s["samples"] / seconds < 5.5 and 1 < s["watts_apu"] < 225
                  for s in tele["sensors"]), "sensor coverage")
        watts = sum(s["watts_apu"] for s in tele["sensors"])
        joules = watts * seconds / sum(r["tokens"] for r in rows)
        traffic = sum(tele["usb4_bytes"]) / 2**30
        first = median(r["first"] for r in rows)
        rates = [r["rate"] for r in rows]
        speed[key] = rates
        power[key] = joules
        summary = (f"| {name} | {n} | {median(rates):.2f} | {harmonic_mean(rates):.2f} | "
                   f"{first:.2f} s | {seconds:.1f} s | {watts:.0f} W | {joules:.2f} | {traffic:.2f} GiB |")
        check(summary in page, "table " + key)
        print(summary)
    check(outcomes[0] == outcomes[1] and sum(outcomes[0][4:]) == 10, "same strict verdicts")
    wins = sum(a > b for a,b in zip(speed["dspark"], speed["dflash2"]))
    check(wins == 19, "per-prompt wins")
    delta = (median(speed["dspark"]) / median(speed["dflash2"]) - 1) * 100
    saving = (1 - power["dspark"] / power["dflash2"]) * 100
    check(f"{delta:.2f}%" in page and f"{saving:.2f}%" in page, "relative improvements")
    print(f"DSpark faster on {wins}/20, median +{delta:.2f}%, energy per token -{saving:.2f}%")


def main():
    data = json.loads(Path(__file__).with_name("budget.json").read_text())
    speed = data["speed"]
    check([r['task'] for r in speed] == stream.FIXED + stream.FIXED[::-1], "speed order")
    for r in speed:
        check(r['reasoning_budget'] == 0 and r['effort'] == 'low', r['task'])
        check(r['first'] == r['visible'] and r['last'] <= r['seconds'], r['task'])
        check(abs((r['tokens'] - 1) / (r['last'] - r['first']) - r['rate']) < .0001, r['task'])
    print("Fixed length, budget 0", json.dumps(stream.summary(speed), sort_keys=True))
    tasks = ["calc", "tool", "schema"] + list(spotcheck.prompts())
    for budget in (0, 128):
        rows = data[f'budget_{budget}']
        check([r['task'] for r in rows] == tasks, 'task order')
        for r in rows:
            name = r["task"]
            body = stream.request("test", "minimax", name, budget)
            check(r["effort"] == body["reasoning_effort"] == 'low', name)
            check(r["reasoning_budget"] == body["reasoning_budget_tokens"] == budget, name)
            check(0 < r["tokens"] <= r["limit"] == body["max_tokens"], name)
            check(0 < r["first"] <= r["visible"] <= r["last"] <= r["seconds"], name)
            check(r["finish"] == ("tool_calls" if name == "tool" else "stop"), name)
            check(r["chars"] > 0 or name == "tool", name)
            check(isinstance(r["valid"], bool) and (budget or not r["reason_chars"]), name)
        strict = rows[3:]
        groups = [sum(r["valid"] for r in strict[start:start+6]) for start in range(0, 24, 6)]
        print(f"Budget {budget}, controls {[r['valid'] for r in rows[:3]]}, "
              f"strict {sum(groups)}/24, groups {groups}, "
              f"median first visible {median(r['visible'] for r in strict):.3f} s, "
              f"median end {median(r['seconds'] for r in strict):.3f} s")


if __name__ == "__main__":
    main()
    draft_comparison()
    target_comparison()
