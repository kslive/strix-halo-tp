"""Cross-check the Q6_K trace, single-kernel trials and automatic dispatch measurements."""
import json
from pathlib import Path
from statistics import median

HERE = Path(__file__).resolve().parent


def check(ok, label):
    if not ok:
        raise ValueError(f"invalid data in {label}")


def main():
    data = json.loads((HERE / "kernels.json").read_text())
    total, ns, calls, percent, groups = data["trace"]
    check(total == 50000 and calls == sum(g[1] for g in groups), "trace totals")
    check(abs(1e8 * sum(g[3] for g in groups) / ns - percent) < .01, "kernel time fraction")
    print(f"{calls:,} of {total:,} calls    {percent:.3f}% of GPU kernel time")
    shapes = [(t, r, k, m) for t in (2, 3, 4, 6)
              for r, k, m in [(1, 4096, 4096), (4, 4096, 4096), (4, 4096, 2048), (4, 8192, 2048),
                              (4, 8192, 4096), (4, 2048, 4096), (4, 4096, 6144), (1, 12288, 4096)]]
    check([tuple(r[:4]) for r in data["rejected"]] == shapes, "rejected variant shapes")
    check(all(r[4] == 4 for r in data["rejected"]) and
          sum(r[5] for r in data["rejected"]) == 335090, "rejected unroll")
    for group, modes in (("sweep", 6), ("selector", 3)):
        for trial in data[group]:
            check([tuple(r[:4]) for r in trial] == shapes, group + " order")
            check(all(len(r) == 5 + modes and all(0 < us < 10000 for us in r[4:]) for r in trial), group)
        n = modes * sum(t * m for t, _, _, m in shapes)
        check(data["counts"][group] == [modes * len(shapes), n, 0], group + " counts")
        print(f"{group}    {len(data[group])} passes    {n:,} comparisons per pass")
    print("tokens  buffers  K       rows    kernel  changes in kernel time, percent")
    for i, shape in enumerate(shapes):
        t, r, k, m = shape
        comp = 4 if m == 2048 or k == 12288 else 3
        times = [100 * (run[i][4 + comp] / run[i][4] - 1) for run in data["sweep"]]
        check(max(times[:2]) < 0, "selection")
        row = data["selector"][0][i]
        times.append(100 * (row[5] / row[4] - 1))
        print("".join(f"{n:8d}" for n in (t, r, k, m, comp)), "  ", " ".join(f"{s:+7.2f}" for s in times))
    savings = [100 * (1 - r[5] / r[4]) for r in data["selector"][0]]
    print(f"Selector    min {min(savings):.2f}%    median {median(savings):.2f}%    max {max(savings):.2f}%")


if __name__ == "__main__":
    main()
