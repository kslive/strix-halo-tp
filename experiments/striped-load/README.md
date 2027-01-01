# GLM-5.3 Flash · reading large tensors once

**[Русский](README.ru.md) · [Home](../../README.md) · [Experiments](../../LAB.md) · [Results](../../RESULTS.md) · [C++ & HIP](../../PATCHES.md)**

[Paired restarts](#paired-restarts) · [Rechecking long inputs](#rechecking-long-inputs) · [How the bytes move](#how-the-bytes-move) · [Build and repeat](#build-and-repeat)

[English](README.md) · [C++](stripe.hpp) · [HIP](stripes.patch) · [JSON](starts.json) · [C++20](../../native/tests/check_stripe.cpp)

Each host keeps a complete GGUF on disk. A reads the shared tensors from both disks in full. B partitions each large read between the hosts. Each GPU receives the same bytes as before. This experiment measures startup with fixed weights and sampling.

<picture>
  <source media="(max-width: 600px)" srcset="../../assets/glm-load-small-v0486b032c64f.svg">
  <img alt="Seconds to a ready GLM-5.3 API in each of eight paired starts. Shorter bars are faster." src="../../assets/glm-load-ve644bac35b88.svg" width="100%">
</picture>

## Paired restarts

A includes the [prompt split](../prompt-partition/). B adds the loader in this directory. Arrows always go from A to B. AB and BA give the order of the two runs.

<!-- stripe-table -->
| Order · seed | Ready, s | Load, s | SSD 0, GB | SSD 1, GB | Total, GB | Passed |
|:--|--:|--:|--:|--:|--:|--:|
| AB · 3767 | 60.60 → 63.90 | 57.85 → 60.23 | 87.33 → 53.06 | 87.33 → 35.92 | 174.66 → 88.99 | 30/35 |
| BA · 5947 | 60.50 → 41.20 | 58.40 → 38.33 | 87.33 → 53.06 | 87.33 → 35.92 | 174.66 → 88.99 | 24/28 |
| AB · 8147 | 66.60 → 51.70 | 64.10 → 48.86 | 87.33 → 53.06 | 87.33 → 35.92 | 174.66 → 88.99 | 3/5 |
| BA · 8387 | 100.50 → 41.60 | 98.21 → 39.20 | 87.33 → 53.07 | 87.33 → 35.92 | 174.66 → 88.99 | 3/5 |
| AB · 9437 | 71.30 → 41.40 | 68.28 → 38.88 | 87.33 → 53.06 | 87.33 → 35.92 | 174.66 → 88.99 | 3/5 |
| BA · 10507 | 59.50 → 42.30 | 57.69 → 39.47 | 87.33 → 53.06 | 87.33 → 35.92 | 174.66 → 88.99 | 3/5 |
| AB · 11491 | 59.60 → 42.40 | 57.12 → 39.51 | 87.33 → 53.06 | 87.33 → 35.92 | 174.66 → 88.99 | 3/5 |
| BA · 12323 | 61.10 → 51.90 | 58.12 → 49.20 | 87.33 → 53.06 | 87.33 → 35.92 | 174.66 → 88.99 | 3/5 |
| **Mean** | 67.46 → 47.05 | 64.97 → 44.21 | 87.33 → 53.06 | 87.33 → 35.92 | 174.66 → 88.99 | — |

Total process reads, mean per start **174.66 → 88.99 GB**. Engine decode on the first 28 tasks in both orders **46.86 → 46.61 tok/s**. Matched responses include failed checks.

| Order | Mean readiness, s | Median, s | Faster | Tied | Slower |
|:--|--:|--:|--:|--:|--:|
| AB | 64.53 → 49.85 | 63.60 → 47.05 | 3/4 | 0 | 1 |
| BA | 70.40 → 44.25 | 60.80 → 41.95 | 4/4 | 0 | 0 |
| All | 67.46 → 47.05 | 60.85 → 42.35 | 7/8 | 0 | 1 |

Reduction in mean time to readiness after leaving out any one pair **23.77% … 34.77%**. Central 95% of the paired bootstrap estimates **16.82% … 42.19%**.

The calculation uses 100 × (1 − sum B / sum A). Each resample keeps four AB and four BA pairs. It enumerates all 65,536 choices with replacement, keeping both times in a pair together. This describes sensitivity to these starts. It cannot remove changes in disk speed over time.
<!-- /stripe-table -->

Each start uses two new processes. The timer begins before the preflight checks and ends once the API reports the expected model. Load uses the coordinator’s own timer. We read the Linux process I/O counters before the first prompt. GB uses decimal units. We keep the system cache intact.

The diagnostic build reads a second copy for byte comparisons. Its 155.5 s to readiness are excluded from the eight timed pairs. Each node already had the GGUF identity. A new or modified file can require another full read on each node.

## Rechecking long inputs

An earlier version opened the transport before allocating model memory. It shortened startup but increased the combined wait for the first token on long inputs from 204.33 to 211.11 seconds (+3.32%) across both orders. We kept it out of service. Across the four baseline runs with both versions, the same two long inputs took between 101.75 and 107.39 seconds per run. That variation is large enough that these timings alone cannot establish a memory layout effect.

The version here reserves tensors, the pinned staging area and workspace before opening that connection. We tested the seven inputs in [BA order](depth-ba.json) first, then checked the same seven at the end of the [AB run](starts.json). The seed is identical. Both runs started fresh and included a warm-up. No cached input tokens were used. The BA pair is excluded from the startup chart.

The first two columns of times sum the seven durations through the last token. The next two sum the wait for the first token on inputs of 27,288 and 36,856 tokens only. All 14 pairs of outputs matched.

| Order | Total A, s | Total B, s | First A, s | First B, s | Passed |
| :-- | --: | --: | --: | --: | --: |
| AB | 183.39 | 185.00 | 107.39 | 108.29 | 7/7 |
| BA | 178.97 | 178.91 | 103.11 | 102.86 | 7/7 |
| Both | 362.35 | 363.91 | 210.50 | 211.15 | 14/14 |

Across both orders, total time changed by **+0.43%**. The first-token sum for long inputs changed by **+0.31%**. With only two observations per prompt and build, the estimate is sensitive to run order.

To repeat the extra comparison, use the command below with seed 3767 and replace the suite with [depth.txt](../verified-drafts/depth.txt). Run B and then A. The [C++ check](../../native/tests/check_stripe_depth.cpp) compares both runs with the original requests and validates both tables.

## How the bytes move

The loader allocates model buffers in their original order. It reads small tensors locally and queues large ones by name. Metadata and workspace are prepared before the transport windows are opened. Each queued tensor must arrive before any dependent conversion. The router starts only after the ranks agree on identity and byte counts. The model still occupies its usual memory on each rank.

Both ranks check the GGUF identity, partition settings and tensor offsets. For tensors at least 16 MiB in size, each full 80 MiB block is split into 48 and 32 MiB. The faster SSD supplies the larger part. A final short block uses a page-aligned boundary where possible. One disk read can overlap the previous transfer.

The GPUs exchange chunks of up to 4 MiB using a symmetric gather. Zero padding keeps the two messages the same size, so bytes sent in each direction can exceed the useful fragment. The two disks supplied 51.405 and 34.271 GB of the 85.676 GB of shared data. These figures exclude smaller tensors and filesystem overhead.

With audit enabled on **both** hosts we copied the 295 reconstructed tensors back from each GPU. We compared all 85,676,015,616 bytes per GPU against a separate read from the local GGUF. Timed runs disable this extra check. [The validator](../../native/src/stripe_data.cpp) replays the split using the [tensor size histogram](sizes.json). It checks 1,205 blocks and 12,377 exchanges.

## Build and repeat

Use the [build](../../docs/BUILD.md) and [run](../../docs/RUN.md) instructions on both hosts. From the repository root, use a fresh directory per build and matching files on both ranks. Both builds below remove later changes to isolate the feature measured here. For daily use, build the [current profile](../verified-drafts/) with all its patches.

~~~bash
set -eu
D="$PWD/experiments/striped-load"
native/build/check_stripe
native/build/check_stripe_data
native/build/pages --check
for v in A B; do
    export SRC_DIR="$PWD/work/striped-$v"
    export BUILD_DIR="$PWD/build/striped-$v"
    native/build/prepare --profile glm-pair --out "$SRC_DIR"
    g="$SRC_DIR/laguna"
    git -C "$g" apply --reverse --check "$D/../field-transfer/glm.patch"
    git -C "$g" apply --reverse "$D/../field-transfer/glm.patch"
    if [ "$v" = A ]; then
        git -C "$g" apply --reverse --check "$D/stripes.patch"
        git -C "$g" apply --reverse "$D/stripes.patch"
    fi
    bash tools/build.sh gufo
    bash tools/build.sh laguna
done
~~~

Use rank0 and rank1 for ROLE. Select the same build on both machines. Restart both for every line of the table, following the indicated order.

~~~bash
v=A
native/build/launch glm53-flash "$ROLE" --root "$ROOT" --rail "$RAIL" \
  --build "$PWD/build/striped-$v" --read-ahead read8 --run
~~~

Use the actual port on the first host. Run once per process pair, with the appropriate seed. The first request warms up the new processes. It is excluded from response metrics.

~~~bash
seed=3767
case "$seed" in
    3767) tests=experiments/block-schedule/broad.txt ;;
    5947) tests=experiments/verified-drafts/mirror.txt ;;
    8147|8387|9437|10507|11491|12323) tests=experiments/paired-load/rjoin.txt ;;
    *) exit 1 ;;
esac
native/build/draft-probe "$PORT" glm-pair glm "$seed" $(cat "$tests")
~~~
