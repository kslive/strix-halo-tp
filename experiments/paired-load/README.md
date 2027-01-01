# DeepSeek V4.1 Flash · sharing SSD reads

**[Русский](README.ru.md) · [Home](../../README.md) · [Experiments](../../LAB.md) · [Results](../../RESULTS.md) · [C++ & HIP](../../PATCHES.md)**

[Paired restarts](#paired-restarts) · [What moves over the link](#what-moves-over-the-link) · [Build and repeat](#build-and-repeat) · [Check the active loader](#check-the-active-loader)

[C++](shared_rows.hpp) · [HIP](relay.patch) · [JSON](starts.json) · [C++20](../../native/tests/check_relay.cpp)

The two machines keep the same seven GGUF shards. At startup rank 0 reads both column ranges for part of each expert tensor. Rank 1 reads its own columns for the remaining rows. The model still runs on both GPUs, using the same quantization and decode schedule.

<picture>
  <source media="(max-width: 600px)" srcset="../../assets/expert-load-small-v26ca08020e2e.svg">
  <img alt="Time until DeepSeek was ready with local reads and with partial transfers, both orders." src="../../assets/expert-load-vd41fc63b0c6e.svg" width="100%">
</picture>

## Paired restarts

A uses [the previous decode schedule](../block-schedule/) and local sliced reads. B adds the loader in this directory. Each arrow always runs from A to B. AB and BA show which build ran first. All measurements use fresh processes and an existing GGUF identity cache. Filesystem caches were left intact. The first hash of new weights can take longer.

<!-- launch-table -->
| Order · seed | Ready, s | Slower load, s | SSD 0, GB | SSD 1, GB | Draft rank | Passed |
|:--|--:|--:|--:|--:|--:|--:|
| AB · 2659 | 77.90 → 41.10 | 73.69 → 38.05 | 104.86 → 140.65 | 99.94 → 64.03 | 0 → 0 | 29/35 |
| BA · 5827 | 53.30 → 53.30 | 50.69 → 50.56 | 104.86 → 140.65 | 99.94 → 64.03 | 0 → 0 | 22/28 |
| AB · 8677 | 64.50 → 49.40 | 61.87 → 46.46 | 104.86 → 140.65 | 99.94 → 64.03 | 0 → 0 | 4/5 |
| BA · 9127 | 52.20 → 41.10 | 49.77 → 38.26 | 104.86 → 140.65 | 99.94 → 64.03 | 0 → 0 | 4/5 |
| AB · 10867 | 64.50 → 41.30 | 61.49 → 38.05 | 104.86 → 140.65 | 99.94 → 64.03 | 0 → 0 | 4/5 |
| BA · 11317 | 52.30 → 41.20 | 49.43 → 37.94 | 104.86 → 140.65 | 99.94 → 64.03 | 0 → 0 | 4/5 |
| AB · 14437 | 74.80 → 41.10 | 72.20 → 38.25 | 104.86 → 140.65 | 99.94 → 64.03 | 0 → 0 | 4/5 |
| BA · 15991 | 52.70 → 41.20 | 49.57 → 38.15 | 104.86 → 140.65 | 99.94 → 64.03 | 0 → 0 | 4/5 |
| **Mean** | 61.52 → 43.71 | 58.59 → 40.72 | 104.86 → 140.65 | 99.94 → 64.03 | — | — |

Total process reads, mean per start **204.80 → 204.68 GB**. Engine decode on the first 28 tasks in both orders **59.98 → 59.71 tok/s**. Matched responses include failed checks.

| Order | Mean readiness, s | Median, s | Faster | Tied | Slower |
|:--|--:|--:|--:|--:|--:|
| AB | 70.42 → 43.23 | 69.65 → 41.20 | 4/4 | 0 | 0 |
| BA | 52.62 → 44.20 | 52.50 → 41.20 | 3/4 | 1 | 0 |
| All | 61.52 → 43.71 | 58.90 → 41.20 | 7/8 | 1 | 0 |

Reduction in mean time to readiness after leaving out any one pair **25.51% … 32.47%**. Central 95% of the paired bootstrap estimates **21.62% … 34.84%**.

The calculation uses 100 × (1 − sum B / sum A). Each resample keeps four AB and four BA pairs. It enumerates all 65,536 choices with replacement, keeping both times in a pair together. This describes sensitivity to these starts. It cannot remove changes in disk speed over time.
<!-- /launch-table -->

The [API retest](../field-transfer/previous/deepseek-v41-flash.json) uses 20 outputs of 320 tokens and 52 checks. It compares the transfer schedule with local reads to the same build with shared reads. [Summary](../block-schedule/#api-retest).

The API timer starts just before the checks and process launch. It stops after the loopback models endpoint returns the expected model and the process checks pass. Poll interval about one second. Load is the larger of the two engine load timers. Process read counters come from `read_bytes` in Linux `/proc/PID/io` before warm-up. They include other engine data. Startup times vary with SSD performance. Eight pairs cannot predict other hardware. The first pair showed a large improvement and the second tied, so we added six more pairs before evaluating the loader.

The first launch pair contains 28 tasks followed by seven additional checks. The reverse order repeats the 28 in reverse. Six short pairs exercise five requests each. A warm-up per process and the diagnostic launch are excluded. [The validator](../../native/src/transfer_load.cpp) rebuilds the requests, checks request hashes, finish states, tool counts, output and reasoning hashes, token counts, pass flags and zero cache hits. Identical failures still count as failures.

## What moves over the link

Both ranks first compare the model identity and transfer plan, then the layout of each tensor. The upload queue gathers the peer columns into a four-slot ring on rank 0, up to 32 MiB per slot. Each transfer waits for its own queue position. The receiver writes directly to the intended GPU address. Each side drains the queue before finishing the upload. A mismatch or transfer failure stops the load.

Rank 0 supplies 3/8 of rank 1’s expert rows. The fraction was chosen for this asymmetric pair. Both endpoints must use matching builds, options and verified weights on a trusted private RDMA link. Test endpoints with similar SSDs or a slower link locally first. Rank 0 needs 128 MiB of temporary GPU storage. No reply is sent over this path.

A separate diagnostic build sets `kCheck = true` in [shared_rows.hpp](shared_rows.hpp) on both hosts before compilation. It reads a second local copy and compares both buffers byte for byte on each side. Both checks passed across 120 tensors and 1,190 transfers. This doubles some reads and needs extra scratch space. Use the default `false` on both hosts for timing.

## Build and repeat

From the repository root on each Linux host, follow [BUILD](../../docs/BUILD.md) and [RUN](../../docs/RUN.md) first. Use a fresh directory per build and keep `ROOT`, `RAIL` and `RANK` from the [model example](../../models/deepseek-v41-flash/#run-it). The public profile includes this change. Remove the later field predictor from both versions, then reverse the loader in A.

~~~bash
set -eu
BIN="$PWD/native/build"
D="$PWD/experiments/paired-load"
profile=deepseek41-q2-pair
"$BIN/check_relay"
"$BIN/check_paired_load"
for v in A B; do
    export SRC_DIR="$PWD/work/reads-$v"
    export BUILD_DIR="$PWD/build/reads-$v"
    "$BIN/prepare" --profile "$profile" --out "$SRC_DIR"
    g="$SRC_DIR/gufo-rx4"
    # Restore the original comparison by removing the later edit predictor on both builds.
    git -C "$g" apply --reverse --check "$D/../edit-cursor/deepseek.patch"
    git -C "$g" apply --reverse "$D/../edit-cursor/deepseek.patch"
    git -C "$g" apply --reverse --check "$D/../repeated-edits/deepseek.patch"
    git -C "$g" apply --reverse "$D/../repeated-edits/deepseek.patch"
    git -C "$g" apply --reverse --check "$D/../field-transfer/deepseek.patch"
    git -C "$g" apply --reverse "$D/../field-transfer/deepseek.patch"
    if [ "$v" = A ]; then
        git -C "$g" apply --reverse --check "$D/relay.patch"
        git -C "$g" apply --reverse "$D/relay.patch"
    fi
    bash tools/build.sh gufo-rx4
done
~~~

Launch the same version on both hosts, rank 0 first. Change `v` for each pass. The switch `--read-slice 1` sets `STRIX_READ_SLICE=1`. The loader also requires TP2 and DSpark.

~~~bash
v=A
"$BIN/pair" deepseek-v41-flash "$RANK" --root "$ROOT" --rail "$RAIL" \
    --build "$PWD/build/reads-$v" --context 1048576 --read-slice 1 \
    --ds-width 2 --ds-ahead 4 --ds-split-ahead 2 --run
~~~

For each seed follow the order in the table. On rank 0 use one line per fresh start, adjusting the port and model name to the local endpoint. The published request hashes use the measured alias `deepseek41-q2-pair`. [The short set](rjoin.txt) is identical in both directions. Check both logs for `STRIX_RELAY` on B and `STRIX_SLICED` on A and B.

~~~bash
probe=native/build/draft-probe
model=deepseek-v41-flash
PORT=19561
"$probe" "$PORT" "$model" deepseek 2659 $(cat experiments/block-schedule/broad.txt)
"$probe" "$PORT" "$model" deepseek 5827 $(cat experiments/verified-drafts/mirror.txt)
"$probe" "$PORT" "$model" deepseek 8677 $(cat experiments/paired-load/rjoin.txt)
"$probe" "$PORT" "$model" deepseek 9127 $(cat experiments/paired-load/rjoin.txt)
"$probe" "$PORT" "$model" deepseek 10867 $(cat experiments/paired-load/rjoin.txt)
"$probe" "$PORT" "$model" deepseek 11317 $(cat experiments/paired-load/rjoin.txt)
"$probe" "$PORT" "$model" deepseek 14437 $(cat experiments/paired-load/rjoin.txt)
"$probe" "$PORT" "$model" deepseek 15991 $(cat experiments/paired-load/rjoin.txt)
~~~

## Check the active loader

Keep one log per GPU per launch, including standard error. Use the [C++ reader](../../native/cli/load-trace.cpp) on those local files. It checks the [event format and counters](load_trace.hpp) for the published 1214 checkpoint, rank order, device windows, draft placement and byte totals. A diagnostic log requires `audit` on both hosts. The JSON includes timings and counters only. Keep the original logs private.

~~~bash
native/build/load-trace local A-rank0.log A-rank1.log
native/build/load-trace shared B-rank0.log B-rank1.log
native/build/load-trace audit audit-rank0.log audit-rank1.log
~~~

The published B run reports `forwarded_bytes=35838443520` and `transfers=1190`. Use `slower_load_ms` to compare engine loads. Measure API readiness with a separate client timer. Matching counters cannot prove both files came from one launch, so keep pairs together.
