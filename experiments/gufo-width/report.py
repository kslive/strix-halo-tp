"""Recompute the eight two-station Qwen4 comparisons."""
import json
from pathlib import Path
import statistics

here = Path(__file__).resolve().parent
runs = json.loads((here / "runs.json").read_text())
page = (here / "README.md").read_text()
if not __debug__:
    raise RuntimeError("Run Python without -O to retain validation")
for slug, variant in [("qwen4-35b-a3b", "Standard"), ("qwen4-35b-a3b-uncensored", "Uncensored"),
                      ("qwen4-35b-a3b-uncensored-repeat", "Repeat")]:
    order = [row["task"] for row in runs[slug]["wr"]["samples"]]
    assert len(order) == 20 and order == order[::-1] and len(set(order)) == 10
    policies = [("wr", "Reference"), ("v100", "100")]
    if variant != "Repeat":
        policies.append(("v180", "180"))
    assert set(runs[slug]) == {k for k, _ in policies}
    for name, label in policies:
        trial = runs[slug][name]
        rows = trial["samples"]
        assert [row["task"] for row in rows] == order
        for row in rows:
            assert row["n"] == row["tokens"] == 320 and row["finish"] == "length"
            assert row["chars"] > 0 and not row["reason_chars"]
            assert abs(319 / (row["last"] - row["first"]) - row["rate"]) < 0.02
        rates = [row["rate"] for row in rows]
        m = statistics.median(rates)
        p = statistics.harmonic_mean(rates)
        a, b = trial["standard"], trial["thinking"]
        assert len(a) == len(b) == 24 and all(type(x) is bool for x in a + b)
        summary = f"| {variant} | {label} | {m:.2f} | {p:.2f} | {sum(a)} | {sum(b)} |"
        if summary not in page:
            raise ValueError(f"Stale summary for {variant}, {label}")
        print(summary)

rep = runs["qwen4-35b-a3b-uncensored-repeat"]
ref, new = rep["wr"], rep["v100"]
assert (ref['standard'],ref['thinking']) == (new['standard'],new['thinking'])
wins = sum(b['rate']>a['rate'] for a,b in zip(ref['samples'],new['samples']))
assert wins == 12
for fn, expected in [(statistics.median, "0.13"),(statistics.harmonic_mean, "0.12")]:
    a,b = [fn([r['rate'] for r in run['samples']]) for run in (ref,new)]
    assert f"{100 * (b/a - 1):.2f}" == expected and expected + '%' in page
