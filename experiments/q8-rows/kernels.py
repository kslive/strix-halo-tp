"""Check the Q8 GPU trial dimensions and print per-shape timings. No HIP installation needed."""
import json
from math import isfinite
from pathlib import Path

HERE = Path(__file__).resolve().parent


def check(ok, label):
    if not ok:
        raise ValueError(f"invalid kernel evidence for {label}")


def selected(tokens, gated, width, rows):
    if gated:
        return 5 if (width, rows) == (2048, 256) else 0
    if (width, rows) == (256, 8192):
        return 4
    if tokens == 4 and width == 2048:
        return {2048: 6, 4608: 4, 6144: 6}.get(rows, 0)
    return 0


def main():
    data = json.loads((HERE / "kernels.json").read_text())
    shapes = [(t, g, k, r) for t in (2, 3, 4)
              for g, k, r in [(0, 2048, 6144), (0, 2048, 4608), (0, 2048, 2048),
                              (0, 256, 2048), (0, 256, 8192), (1, 2048, 256)]]
    check(len(shapes) == 18, "shape count")
    for group in ("sweep", "selector"):
        evidence = data[group]
        check(len(evidence["rounds"]) == 2, group)
        # Each token count also has four small/padded cases and one padded gate.
        expected = [(s[0], s[3], 9 if s[1] else 6) for s in shapes]
        expected += [(t, r, 6) for t in (2, 3, 4) for r in (64, 72, 64, 72, 256)]
        modes = [(n if group == "sweep" else 3) for _, _, n in expected]
        values = sum(t*r*n for (t, r, _), n in zip(expected, modes))
        check((evidence["tests"], evidence["values"], evidence["mismatches"]) ==
              (sum(modes), values, 0), group + " counters")
        for rows in evidence["rounds"]:
            check([tuple(r[:4]) for r in rows] == shapes, group + " order")
            for shape, r, n in zip(shapes, rows, modes):
                check(len(r) == 5 + n, shape)
                check(all(x > 0 and isfinite(x) for x in r[4:]), shape)
        print(f"{group}    {sum(modes)} comparisons per pass    {values:,} values    two passes")
    print("tokens  gate  K     rows  mode    component time change    selector time change")
    chosen = 0
    for i, shape in enumerate(shapes):
        mode = selected(*shape)
        if not mode:
            continue
        chosen += 1
        gains = [100*(r[i][4+m]/r[i][4]-1)
                 for group, m in (("sweep", mode), ("selector", 1))
                 for r in data[group]["rounds"]]
        check(max(gains[:2]) < -1, shape)
        print("".join(f"{z:6d}" for z in (*shape, mode)), "  ",
              " ".join(f"{v:+7.2f}%" for v in gains))
    check(chosen == 9, "selection")
    prof = data["profile"]
    check(len(prof) == 15 and len({tuple(r[0]) for r in prof}) == 15, "profile")
    check(all(t in (2, 3, 4) and type(g) is bool and rows > 0 and n > 0 and us > 0 and 0 < pct < 100
              for (t, g, rows), n, us, pct in prof), "profile values")
    print(f"Profiled groups    {sum(r[1] for r in prof):,} calls    {sum(r[3] for r in prof):.3f}% of GPU time")


if __name__ == "__main__":
    main()
