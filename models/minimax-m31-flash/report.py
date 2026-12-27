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
