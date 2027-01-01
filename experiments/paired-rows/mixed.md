# Loading Qwen expert weights across two SSDs

[Русский](mixed.ru.md) · [Home](../../README.md) · [Flash Q2 starts](README.md)

Each host keeps a complete GGUF on disk. A reads locally. In B, the stations send selected columns to the other GPU over their existing USB4 connection. This reduces redundant reads where a single disk sector contains data for both GPUs. We keep the original precision, model split and verification path.

<picture>
  <source media="(max-width: 600px)" srcset="../../assets/qwen-start-small-v8394bd62a4b9.svg">
  <img alt="Mean time to a ready API and total disk reads across two stations." src="../../assets/qwen-start-v964e11948223.svg" width="100%">
</picture>

Times run from a new process start to API readiness. Shorter bars mean a shorter wait. Every row uses its own paired baseline. The [previous Flash Q2 series](README.md) contributes eight pairs. Each additional row uses six pairs. The OS page cache stays enabled. The SSDs differ in read speed.

## Profiles and files

**Qwen3.8 Flash Next Q4** · `qwen-quality-pair` · [C++](flash-q4.patch) · [paired_reads.hpp](paired_reads.hpp) · [sizes](flash-q4-sizes.json) · [measurements](flash-q4.json)

A uses local reads with wide rows read in slices. B shares 7/8 of rank 1’s assigned rows for down projections only.

<!-- mixed-data -->
## Qwen3.8 Flash Next Q4

**API ready** in 30.88 → 19.98 s on average. Mean time to load weights 28.55 → 17.55 s. Data read by both processes 118.43 → 90.85 GB.

B was ready first in 5 of 6 pairs. Time saved 35.29%. The middle 95% of paired resamples by launch order span 22.43% … 43.93%. Omitting one pair at a time gives 31.80% … 42.20%.

Each start transferred 13785497600 bytes in 447 messages. Both ranks checked the payload against their own files in a separate run. Identical answers 83/83. Passed 69/83. The 56 shared requests after warmup took 140.55 → 140.60 s. Decode rate 131.40 → 131.35 tok/s.

| Order | Set | API ready, s | Load, s | Read, GB | Matched | Passed |
|:--|--:|--:|--:|--:|--:|--:|
| AB | 5138 | 30.10 → 30.20 | 27.49 → 27.67 | 118.43 → 90.85 | 35 | 30 |
| BA | 7743 | 35.60 → 17.80 | 33.13 → 15.67 | 118.43 → 90.85 | 28 | 23 |
| AB | 1235 | 30.30 → 18.00 | 27.98 → 15.36 | 118.43 → 90.85 | 5 | 4 |
| BA | 2479 | 30.00 → 17.90 | 27.49 → 15.36 | 118.43 → 90.85 | 5 | 4 |
| AB | 3593 | 30.10 → 18.10 | 27.70 → 15.47 | 118.43 → 90.85 | 5 | 4 |
| BA | 6714 | 29.20 → 17.90 | 27.49 → 15.78 | 118.43 → 90.85 | 5 | 4 |
<!-- /mixed-data -->

## What the comparison covers

The diagnostic pair checks the transferred bytes against the original data on each host. Two pilot pairs check both orders. We exclude all three from the time comparison and keep them under `diagnostic` and `pilots`. We alternate AB and BA for the six timed pairs, with one warmup after each start. All times list A first, even when B ran first.

Each pair has equal weight. For the descriptive interval we resample three AB pairs and three BA pairs with replacement, enumerating all 729 draws. We also remove each pair in turn. Six pairs describe this setup only. The load timer ends on the slower rank. Disk reads are process counters in decimal GB. Decode rates exclude load time and use all tokens on the same 56 requests, including incorrect answers.

The [C++ reader](../../native/src/mixed_evidence.cpp) regenerates request hashes and checks the [packet sizes](mixed_layout.hpp), timings and response hashes. A faster startup must win at least five pairs and both orders on average, with over 8% savings on readiness and load time and over 7% fewer bytes read. No pair can account for the whole gain. Absolute decode rate change and any increase in elapsed time on the two long runs must each be below 2.5%.

## Reproduce the runs

Follow [BUILD](../../docs/BUILD.md) and [RUN](../../docs/RUN.md) on both hosts. Work in fresh directories. The first block builds both versions. The second launches the selected build on each host, rank0 first. Set ROLE, ROOT and RAIL according to RUN. Use the same version on both hosts. For the third block, run one SET on rank0 per start. Set MODEL and PORT to the served name and port. The examples use the public names. To match the recorded request hashes, omit `--run` on both hosts. In the printed command change only the value of `--served-model-name` to the `PROFILE` from the first block. Run that command in the indicated working directory. Use the same alias for `MODEL` in the third block.

For the byte audit, create a separate B build with kCheck set to true in the reader header on both hosts. Use SET=6853 for this check, 2719 then 9747 for the pilots, then the six sets in table order. Keep the two stderr logs per run private. The last block reads both logs and emits numeric counters plus the mode.

### Qwen3.8 Flash Next Q4

~~~bash
set -eu
BIN="$PWD/native/build"
D="$PWD/experiments/paired-rows"
PROFILE=qwen-quality-pair
ID=qwen38-flash-next-q4
for v in A B; do
    export SRC_DIR="$PWD/work/shared-$ID-$v"
    export BUILD_DIR="$PWD/build/shared-$ID-$v"
    "$BIN/prepare" --profile "$PROFILE" --out "$SRC_DIR"
    if [ "$v" = A ]; then
        git -C "$SRC_DIR/gufo-rx4" apply --reverse --check "$D/flash-q4.patch"
        git -C "$SRC_DIR/gufo-rx4" apply --reverse "$D/flash-q4.patch"
    fi
    bash tools/build.sh gufo-rx4
done
~~~

~~~bash
v=A
native/build/launch qwen38-flash-next-q4 "$ROLE" --root "$ROOT" --rail "$RAIL" \
  --build "$PWD/build/shared-qwen38-flash-next-q4-$v" --read-ahead width-fixed --run
~~~

~~~bash
set -eu
PORT=8080
MODEL=qwen38-flash-next-q4
SET=5138
case "$SET" in
    5138) SUITE=block-schedule/broad ;;
    7743) SUITE=verified-drafts/mirror ;;
    6853|2719|9747|1235|2479|3593|6714) SUITE=paired-load/rjoin ;;
    *) exit 2 ;;
esac
native/build/draft-probe "$PORT" "$MODEL" qwen "$SET" $(cat "experiments/$SUITE.txt")
~~~

~~~bash
native/build/mixed-row-trace qwen-quality-pair local A-rank0.log A-rank1.log
native/build/mixed-row-trace qwen-quality-pair shared B-rank0.log B-rank1.log
native/build/mixed-row-trace qwen-quality-pair audit audit-rank0.log audit-rank1.log
~~~

<!-- mixed-api -->
### API retest

We ran the prior loader first, then the deployed build. All 72 outputs per model matched, including failures. Timings cover 20 streams of 320 tokens after warm-up. The loader acts at startup. A single fixed-order pass cannot establish a lasting change in generation speed.

| Model | Median tok/s | First token, ms | Total, s | Smoke | Graded | Prior file |
|:--|--:|--:|--:|--:|--:|
| [Qwen3.8 Flash Next Q4](../verified-drafts/api/qwen38-flash-next-q4.json) | 76.281 → 77.028 | 177.457 → 176.916 | 84.091 → 82.818 | 3/4 | 38/48 | [JSON](previous/qwen38-flash-next-q4.json) |

**How much the prompts matter**

The ten prompts run once in each direction on both builds. A win means the new build streamed the same answer faster. The percentages compare medians of 319 divided by the time from the first to the last token. The last column drops one prompt and its repeat at a time, then gives the smallest and largest change across the ten sets of 18 answers. This range describes sensitivity to prompt selection.

| Model | Wins | All 20 | First 10 | Reverse 10 | Drop one pair |
|:--|--:|--:|--:|--:|--:|
| Qwen3.8 Flash Next Q4 | 17/20 | +0.98% | +1.90% | +0.10% | +0.12% … +1.87% |
<!-- /mixed-api -->
