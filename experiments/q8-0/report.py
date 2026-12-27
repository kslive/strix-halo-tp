"""Recompute the elapsed time table from both Q8_0 fixtures. Standard library only."""
import csv
from collections import defaultdict
from pathlib import Path
from statistics import median


def require(ok, label):
    if not ok:
        raise ValueError(f"Bad Q8_0 record for {label}")


def main():
    variants = ("ref", "a", "b", "c", "d", "e", "f")
    cases = {(k, m, n) for k, m in [(4096, 6144), (4096, 4096), (4096, 1024),
                                     (4096, 8192), (1024, 4096)] for n in (2, 3, 4, 7)}
    groups = defaultdict(dict)
    order = {}
    here = Path(__file__).resolve().parent
    with (here / "timings.csv").open(newline="") as file:
        for i, row in enumerate(csv.DictReader(file), 2):
            size = int(row["buffers"])
            kernel = row["kernel"]
            repeat = int(row["pass"])
            slot = int(row["sequence"])
            case = tuple(int(row[k]) for k in ("k", "m", "n"))
            require(size in (1, 12) and kernel in variants and case in cases, i)
            count = 7 if size == 12 else 5 if kernel == "ref" else 2
            require(1 <= repeat <= count, i)
            key = (size, kernel, repeat)
            require(order.setdefault((size, slot), key) == key and case not in groups[key], i)
            lo, mid, hi = [float(row[k]) for k in ("lo_us", "median_us", "hi_us")]
            require(0 < lo <= mid <= hi < 1e5, i)
            groups[key][case] = mid
    require(len(order) == len(groups) == 66, "group count")
    for size, slots in [(1, 17), (12, 49)]:
        print(f"{size} buffers")
        for slot in range(slots):
            series = order[(size, slot+1)]
            require(set(groups[series]) == cases, series)
        if size == 12:
            for start in range(0, slots, 7):
                require({order[(size, start+j+1)][1] for j in range(7)} == set(variants), start)
        for k in variants:
            count = 7 if size == 12 else 5 if k == "ref" else 2
            runs = [groups[(size, k, i+1)] for i in range(count)]
            score = sum(median(r[case] for r in runs) for case in sorted(cases))
            if k == "ref":
                base = score
            delta = 100 * (score / base - 1)
            hint = ""
            if size == 12:
                diff = [100 * (sum(r.values()) / sum(groups[(size, "ref", i+1)].values()) - 1)
                        for i, r in enumerate(runs)]
                hint = f"    paired range {min(diff):+.2f}% ... {max(diff):+.2f}%"
            print(f"{k:3s} {score:7.1f} us    {delta:+.2f}%{hint}")


if __name__ == "__main__":
    main()
