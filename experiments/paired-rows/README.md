# Qwen3.8 Flash Next Q2 · reading expert rows together

**[Русский](README.ru.md) · [Home](../../README.md) · [Experiments](../../LAB.md) · [Results](../../RESULTS.md) · [C++ & HIP](../../PATCHES.md)**

[How the loader works](#how-the-loader-works) · [Choosing a fraction](#choosing-a-fraction) · [Eight confirmation pairs](#eight-confirmation-pairs) · [Long inputs](#long-inputs) · [Reproduce the comparison](#reproduce-the-comparison)

[Model](../../models/qwen38-flash-next-q2/) · [C++ patches, launch pairs and instructions](mixed.md)

**24.99 → 12.10 s** to a ready API, faster in **8/8** launch pairs. All 93 responses matched, including 24 that failed their checks. These are fresh process starts on two machines with different SSD speeds. We did not flush the operating system cache.

<picture>
  <source media="(max-width: 600px)" srcset="../../assets/qwen-load-small-v7157fb9ead02.svg">
  <img alt="Qwen3.8 Flash Q2 time to ready in eight paired launches." src="../../assets/qwen-load-v36ecb841142b.svg" width="100%">
</picture>

## How the loader works

Each GPU needs half of each expert row. In A, both processes read the same files and discard the other half. In B, rank 0 reads 7/8 of the rows for both GPUs. It places its own columns on the first GPU and sends the other columns to rank 1. Both processes read the remaining rows independently. The [C++ pipeline](paired_reads.hpp) uses four 32 MiB transfer slots.

The [engine patch](rows.patch) checks the source files and exchanges their GGUF identities and the transfer plan before use. For this [layout](sizes.json), 144 matrices produce 576 messages and 14.86 GB of payload. A separate diagnostic load compared every transferred byte to a local read on both machines. It is excluded from all timed pairs.

Both hosts still keep a complete GGUF on disk. The weight precision, the GPU placement of model layers and the decoding path are unchanged. The improvement is specific to startup and depends on the disks and the link.

## Choosing a fraction

The [pilot](selection.json) ran BA and AB at each fraction, with five requests per pair. Each cell lists the two starts in that order. We chose 7/8 by the lowest average time for B. These timings do not count toward the eight launch pairs below.

| Fraction | Sent, GB | A ready, s | B ready, s | Identical | Passed |
|:--|--:|--:|--:|--:|--:|
| 3/8 | 6.37 | 31.10 / 22.10 | 14.50 / 15.10 | 10/10 | 6/10 |
| 5/8 | 10.62 | 36.70 / 20.00 | 11.90 / 13.80 | 10/10 | 6/10 |
| 7/8 | 14.86 | 20.50 / 30.30 | 12.10 / 12.30 | 10/10 | 6/10 |

## Eight confirmation pairs

Each row compares a fresh A with a fresh B. The [timings](starts.json) include the slower of the two engine load timers and the wait until the API responds. SSD columns report per-process read counters. The first request warms up each process and is excluded from the answer counts.

<!-- qrows-table -->
| Order · seed | Ready, s | Load, s | SSD 0, GB | SSD 1, GB | Total, GB | Passed |
|:--|--:|--:|--:|--:|--:|--:|
| AB · 3699 | 31.90 → 11.80 | 28.49 → 9.84 | 38.04 → 38.04 | 38.04 → 8.30 | 76.07 → 46.34 | 29/35 |
| BA · 4338 | 36.20 → 11.90 | 34.41 → 9.74 | 38.04 → 38.04 | 38.04 → 8.30 | 76.07 → 46.34 | 22/28 |
| AB · 4812 | 20.40 → 12.00 | 17.58 → 9.84 | 38.04 → 38.04 | 38.04 → 8.30 | 76.07 → 46.34 | 3/5 |
| BA · 5376 | 20.10 → 12.20 | 17.89 → 9.85 | 38.04 → 38.04 | 38.04 → 8.30 | 76.07 → 46.34 | 3/5 |
| AB · 6629 | 20.70 → 11.90 | 17.98 → 9.84 | 38.04 → 38.04 | 38.04 → 8.30 | 76.07 → 46.34 | 3/5 |
| BA · 7049 | 30.50 → 12.60 | 28.39 → 9.84 | 38.04 → 38.04 | 38.04 → 8.30 | 76.07 → 46.34 | 3/5 |
| AB · 8174 | 20.10 → 12.20 | 17.58 → 9.85 | 38.04 → 38.04 | 38.04 → 8.30 | 76.07 → 46.34 | 3/5 |
| BA · 9332 | 20.00 → 12.20 | 17.68 → 9.84 | 38.04 → 38.04 | 38.04 → 8.30 | 76.07 → 46.34 | 3/5 |
| **Mean** | 24.99 → 12.10 | 22.50 → 9.83 | 38.04 → 38.04 | 38.04 → 8.30 | 76.07 → 46.34 | — |

Total process reads, mean per start **76.07 → 46.34 GB**. Engine decode on the first 28 tasks in both orders **154.34 → 154.62 tok/s**. Matched responses include failed checks.

| Order | Mean readiness, s | Median, s | Faster | Tied | Slower |
|:--|--:|--:|--:|--:|--:|
| AB | 23.27 → 11.98 | 20.55 → 11.95 | 4/4 | 0 | 0 |
| BA | 26.70 → 12.23 | 25.30 → 12.20 | 4/4 | 0 | 0 |
| All | 24.99 → 12.10 | 20.55 → 12.10 | 8/8 | 0 | 0 |

Reduction in mean time to readiness after leaving out any one pair **48.14% … 52.97%**. Central 95% of the paired bootstrap estimates **43.12% … 59.01%**.

The calculation uses 100 × (1 − sum B / sum A). Each resample keeps four AB and four BA pairs. It enumerates all 65,536 choices with replacement, keeping both times in a pair together. This describes sensitivity to these starts. It cannot remove changes in disk speed over time.
<!-- /qrows-table -->

### API retest

After switching to [shared reads](rows.patch), we repeated [72 requests](../edit-cursor/previous/qwen38-flash-next-q2.json) on the prior and the installed build. Every response matched. Speed uses 20 streams of 320 tokens. A ran first, then B. Startup is excluded. [Prior API data](previous/qwen38-flash-next-q2.json).

| Build | Median tok/s | First token, ms | Sum to token 320, s | Smoke | Graded |
|:--|--:|--:|--:|--:|--:|
| A | 93.049 | 181.288 | 70.863 | 3/4 | 35/48 |
| B | 93.076 | 180.634 | 71.193 | 3/4 | 35/48 |

## Long inputs

We [repeated seven requests](depth-ba.json) with the same inputs and seed, starting B before A. The first-token columns sum the two waits for prompts of 36,389 and 48,814 tokens. Overall response time covers all seven requests in each order.

| Order | All 7 before, s | After, s | First token A, s | B, s | Passed |
|:--|--:|--:|--:|--:|--:|
| AB | 88.23 | 88.19 | 60.82 | 60.89 | 7/7 |
| BA | 87.86 | 87.81 | 60.91 | 60.91 | 7/7 |
| Both | 176.09 | 176.01 | 121.73 | 121.80 | 14/14 |

## Reproduce the comparison

Follow [BUILD](../../docs/BUILD.md) and [RUN](../../docs/RUN.md) on both Linux hosts. Use fresh directories. The [Q2 profile](../verified-drafts/profiles.json) applies the verified draft code before this loader. A reads locally. B adds only the shared reader.

~~~bash
set -eu
BIN="$PWD/native/build"
D="$PWD/experiments/paired-rows"
for t in check_qwen_handoff check_qwen_layout check_row_trace check_reader_data; do
    "$BIN/$t"
done
for v in A B; do
    export SRC_DIR="$PWD/work/paired-rows-$v"
    export BUILD_DIR="$PWD/build/paired-rows-$v"
    stage=--before
    if [ "$v" = B ]; then stage=--through; fi
    "$BIN/prepare" --profile qwen-fast-pair "$stage" paired-rows --out "$SRC_DIR"
    bash tools/build.sh gufo-rx4
done
~~~

Set ROLE to rank0 or rank1 and use the same build on both hosts. Start rank0 first. Change v for each start, following the table above.

~~~bash
v=A
native/build/launch qwen38-flash-next-q2 "$ROLE" --root "$ROOT" --rail "$RAIL" \
  --build "$PWD/build/paired-rows-$v" --read-ahead line6 --run
~~~

Run one set per start on rank0. Set MODEL and PORT to the served name and port. The public preset uses the name below. To reproduce the recorded request hashes, serve the same model under qwen-fast-pair and pass that name as MODEL. For the reverse long replay use SET=3699 and SUITE=verified-drafts/depth after the case block.

~~~bash
set -eu
PORT=8080
MODEL=qwen38-flash-next-q2
SET=3699
case "$SET" in
    3699) SUITE=block-schedule/broad ;;
    4338) SUITE=verified-drafts/mirror ;;
    4812|5376|6629|7049|8174|9332) SUITE=paired-load/rjoin ;;
    *) exit 2 ;;
esac
native/build/draft-probe "$PORT" "$MODEL" qwen "$SET" $(cat "experiments/$SUITE.txt")
~~~

For the separate byte check, make a third fresh B build with kCheck set to true in paired_reads.hpp on both hosts. Keep all other options fixed. Capture separate standard error logs on both hosts. Run [row-trace](../../native/cli/row-trace.cpp) on those local logs. It checks both roles, byte counts and packet counts and prints only numeric results and the mode.

~~~bash
native/build/row-trace local A-rank0.log A-rank1.log
native/build/row-trace shared B-rank0.log B-rank1.log
native/build/row-trace audit audit-rank0.log audit-rank1.log
~~~
