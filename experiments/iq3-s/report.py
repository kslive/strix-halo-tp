"""Validate layouts and summarize the synthetic IQ3_S trials."""
from collections import defaultdict
import csv
from pathlib import Path
import statistics

here = Path(__file__).resolve().parent
runs = defaultdict(dict)
with (here / "timings.csv").open(newline="") as stream:
    for row in csv.DictReader(stream):
        key = (row["series"], row["run"], row["variant"])
        case = (int(row["proposals_plus_one"]), int(row["layout"]))
        timing = tuple(float(row[k]) for k in ("p15_us", "median_us", "p85_us"))
        if case in runs[key] or not (0 < timing[0] <= timing[1] <= timing[2]):
            raise ValueError(f"Bad sample in {key}, {case}")
        runs[key][case] = timing[1]
cases = {(k, j) for k in (2, 3, 4, 7) for j in range(7)}
values = defaultdict(list)
if len(runs) != 19:
    raise ValueError("Unexpected run count")
for (series, run, variant), times in runs.items():
    if cases != set(times):
        raise ValueError(f"Missing test case for {series}, {run}, {variant}")
    values[series, variant].extend(times.values())
page = (here / "README.md").read_text()
for (series, variant), medians in sorted(values.items()):
    label = "Reference" if variant == "reference" else f"[{variant.upper()}]({variant}.patch)"
    check = f"| {series} | {label} | {statistics.mean(medians):.2f} |"
    if check not in page:
        raise ValueError(f"Missing {check}")
    print(check)
