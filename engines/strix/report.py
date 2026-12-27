"""Print paired transport measurements, aggregated only across matching runs."""
import json
from pathlib import Path
from statistics import median

SIZES = (64, 4096, 12288, 24576, 49152, 98304, 262144)
HERE = Path(__file__).resolve().parent


def require(ok):
    if not ok:
        raise ValueError("Incomplete transport measurement")


def main():
    series = json.loads((HERE / "transport.json").read_text())
    require(len(series) == 8)
    buckets = {}
    for trial in series:
        rows = trial["trials"]
        require(len(rows) == 14)
        require({(r["bytes"], r["gap_us"]) for r in rows} == {(s, g) for s in SIZES for g in (0, 500)})
        require(len({r["transport"] for r in rows}) == 1)
        for row in rows:
            require(row["keepalive_us"] == 0)
            for x in ("rtt", "exchange"):
                require(0 < row[x + "_p50_us"] <= row[x + "_p99_us"])
                require(row[x + "_mean_us"] > 0)
            key = row["transport"]
            if key == "rdma":
                key += f" {trial['spin_us']} / {trial['inline_bytes']}"
            else:
                require(key == "tcp")
            bucket = (key, row["bytes"], row["gap_us"])
            buckets.setdefault(bucket, []).append(row)
    require(len(buckets) == 2 * len(SIZES) * 4)
    print("transport     bytes   gap    exchange P50     P99 max    RTT P50    mean exchange (us)")
    for (mode, size, gap), rows in sorted(buckets.items()):
        require(len(rows) == 2)
        med = median(r["exchange_p50_us"] for r in rows)
        tail = max(r["exchange_p99_us"] for r in rows)
        rtt = median(r["rtt_p50_us"] for r in rows)
        mean = median(r["exchange_mean_us"] for r in rows)
        print(f"{mode:13} {size:7} {gap:5} {med:15.2f} {tail:11.2f} {rtt:10.2f} {mean:13.2f}")


if __name__ == "__main__":
    main()
