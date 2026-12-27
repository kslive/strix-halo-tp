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
