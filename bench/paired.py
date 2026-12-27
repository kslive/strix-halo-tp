"""Compare matched single-stream runs on the forward and reverse benchmark sequence."""


def check(ok, label):
    if not ok:
        raise ValueError(f"Bad measurement for {label}")


def matched(trials):
    """Report each repeat against its own reference and account for repeated prompts."""
    clocks = {r["round"]: r for r in trials if r["mode"] == 0}
    by_mode = {}
    grouped = {}
    for trial in trials:
        check(trial["round"] in clocks, "missing matched control")
        control = clocks[trial["round"]]
        if trial["mode"] == 0:
            continue
        a, b = control["speed"], trial["speed"]
        paired = list(zip(a, b))
        check(len(a) == len(b) == 20 and all(x["task"] == y["task"] and
              x["tokens"] == y["tokens"] == 320 for x, y in paired), "matching prompts and lengths")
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
        aggregate = grouped.setdefault(key, {})
        for task, (x, y) in by_task.items():
            total = aggregate.setdefault(task, [0.0, 0.0])
            total[0] += x
            total[1] += y
        print(f"mode {key} round {trial['round']}    {pct:+.2f}%    "
              f"wins {faster}/20 requests, {wins}/10 prompt pairs")
        leave_one_out = [100 * ((baseline - x) / (variant - y) - 1) for x, y in by_task.values()]
        print(f"    leave one prompt out    {min(leave_one_out):+.2f}% to {max(leave_one_out):+.2f}%")
        if "quality" in trial:
            check("quality" in control, "missing matched quality set")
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
            totals = grouped[key]
            check(len(totals) == 10, "repeated prompt set")
            wins = sum(m > n for m, n in totals.values())
            omit = [100 * ((base - x) / (trial - y) - 1) for x, y in totals.values()]
            print(f"    combined    wins {wins}/10 prompts    "
                  f"leave one prompt out    {min(omit):+.2f}% to {max(omit):+.2f}%")


def telemetry(trials):
    """Check station counters for the intervals covered by timed requests."""
    for run in trials:
        duration = sum(s["seconds"] for s in run["speed"])
        tokens = sum(s["tokens"] for s in run["speed"])
        check(tokens == 6400, "number of generated tokens")
        stations = run["sensors"]
        check(len(stations) == 2, "station count")
        for row in stations:
            check(abs(row["seconds"] - duration) < .002, "speed interval")
            check(-.15 < row["unaccounted_s"] < .45, "logging overhead")
            check(2.8 * duration <= row["power_samples"] <= 5.5 * duration, "power samples")
            check(1.5 * duration <= row["temperature_samples"] <= 2.5 * duration, "temperature samples")
            check(0 < row["max_gap_s"] < 1.6, "sample gap")
            watts = row["mean_watts"]
            check(0 < watts < 225 and 0 < row["min_available_gib"] < 130, "power and memory")
            check(abs(row["joules_per_token"] - watts * duration / tokens) < .00015, "energy")
            check(0 < row["peak_gfx_c"] < 130 and 0 < row["peak_tctl_c"] < 130, "temperature")
            check(0 < row["median_gpu_mhz"] <= 4000, "frequency")
            check(row["rdma_gib"] > 0 and type(row["rx_lost_frames"]) is int and
                  row["rx_lost_frames"] >= 0, "transport")
        left, right = stations
        # The counters are sampled independently. Each endpoint sees both directions.
        check(abs(left["rdma_gib"] - right["rdma_gib"]) < max(1.5, .03*left["rdma_gib"]),
              "endpoint traffic")
        power = sum(r["mean_watts"] for r in stations)
        energy = power * duration / tokens
        lost = sum(r["rx_lost_frames"] for r in stations)
        print(f"mode {run['mode']} round {run['round']}    "
              f"{power:.2f} W combined    {energy:.3f} J/token    "
              f"RDMA {left['rdma_gib']:.2f}/{right['rdma_gib']:.2f} GiB    "
              f"RX lost {lost}")
