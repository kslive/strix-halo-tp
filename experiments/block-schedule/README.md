# DeepSeek V4.1 Flash · overlapping transfers

**[Русский](README.ru.md) · [Home](../../README.md) · [Experiments](../../LAB.md) · [Results](../../RESULTS.md) · [C++ & HIP](../../PATCHES.md)**

[What changed](#what-changed) · [Paired results](#paired-results) · [Uncertainty and longer inputs](#uncertainty-and-longer-inputs) · [Sampling and tools](#sampling-and-tools) · [API retest](#api-retest) · [Build and repeat](#build-and-repeat)

[Source patch](span.patch) · [First round](../verified-drafts/)

Both GPUs can start exchanging the shared expert’s output while the selected experts are still running. A is the previous C++ profile. B extends the scheduling rule to verified blocks up to 16 rows. Both builds use the same weights and draft model.

<a href="results/deepseek.json">
  <picture>
    <source media="(max-width: 600px)" srcset="../../assets/block-speed-small-vf3cf767ca108.svg">
    <img alt="Decode speed with the new transfer order for DeepSeek on two GPUs, both launch orders and the 95% interval." src="../../assets/block-speed-v6e0f520be92e.svg">
  </picture>
</a>

## What changed

A uses [the agreed split](../deepseek-overlap/combined/) on the original eligible 2–5 row blocks. B adds a version tag to the existing model identity check on both ranks. A scoped C++ guard enables split mode 2 only inside a synchronous DSpark step on resident experts. The row count must match the verified block and be between 2 and 16. An existing order takes precedence. The change leaves prompt processing, sampler state and unsupported shapes on their original paths.

Both ranks logged 11 sizes in each order. The first pair used 2, 3, 4, 5, 6, 8, 10, 11, 13, 14 and 16. The reverse order saw 9 instead of 14. There are no task identifiers or prompt strings in the engine patch.

## Paired results

We ran 28 tasks twice with different input sets, reversing task and build order. The engine rate divides all generated tokens by total decode time. It includes incorrect answers. Request time also includes prompt processing. In the first half prompt processing took 23.85 → 18.68 s. In the other half it took 18.79 → 19.61 s. Only the decode gain held in both orders.

<!-- schedule-table -->
### DeepSeek V4.1 Flash

Paired responses **56/56**  ·  Passed in both builds **44/56**  ·  [Measurements](results/deepseek.json)

| Requests | Pass | Total seconds | Time saved | Decode tok/s | First event, ms | Faster |
| :-- | --: | --: | --: | --: | --: | --: |
| All responses | 44/56 | 220.71 → 212.59 | 3.7% | 58.3 → 59.6 | 463 → 446 | 46/56 |
| Original first | 22/28 | 112.84 → 105.75 | 6.3% | 58.4 → 59.7 | 489 → 446 | 25/28 |
| Patch first | 22/28 | 107.87 → 106.84 | 1.0% | 58.3 → 59.5 | 439 → 460 | 21/28 |
| Passed only | 44/44 | 208.27 → 200.31 | 3.8% | 58.0 → 59.3 | 463 → 446 | 37/44 |
| Tools, passed | 6/6 | 17.20 → 16.71 | 2.9% | 72.9 → 74.3 | 941 → 877 | 5/6 |
| Data and edits, passed | 14/14 | 54.15 → 51.45 | 5.0% | 75.0 → 79.1 | 533 → 527 | 13/14 |
| Open generation, nonempty | 16/16 | 110.72 → 109.68 | 0.9% | 48.0 → 48.5 | 246 → 244 | 14/16 |
| Long inputs | 4/4 | 24.53 → 20.77 | 15.3% | 80.9 → 82.2 | 4921 → 4363 | 2/4 |
| Short checks | 4/10 | 4.30 → 4.23 | 1.6% | 42.6 → 42.1 | 230 → 225 | 8/10 |

Same failures in both builds `calc` (2/2), `deliver` (2/2), `exclude` (2/2), `spot_04` (2/2), `spot_17` (2/2), `tools` (2/2).

<details>
<summary>Breakdown by prompt, including failures</summary>

| Task | Pass | Total seconds | Time saved | Decode tok/s | First event, ms | Faster |
| :-- | --: | --: | --: | --: | --: | --: |
| `array` | 2/2 | 4.06 → 3.94 | 2.9% | 92.1 → 94.9 | 444 → 431 | 1/2 |
| `batch` | 2/2 | 6.19 → 5.88 | 5.1% | 73.1 → 75.8 | 956 → 877 | 2/2 |
| `bundle` | 2/2 | 8.15 → 8.13 | 0.3% | 73.0 → 73.1 | 927 → 919 | 1/2 |
| `calc` | 0/2 | 1.42 → 1.32 | 7.1% | 39.3 → 40.8 | 280 → 244 | 2/2 |
| `caps` | 2/2 | 0.74 → 0.80 | -8.4% | 73.4 → 59.4 | 217 → 213 | 1/2 |
| `deliver` | 0/2 | 2.97 → 2.96 | 0.4% | 70.8 → 69.8 | 865 → 878 | 1/2 |
| `edit_py` | 2/2 | 8.15 → 7.62 | 6.4% | 77.2 → 82.6 | 583 → 550 | 2/2 |
| `en_city` | 2/2 | 18.93 → 18.72 | 1.1% | 34.7 → 35.1 | 253 → 245 | 2/2 |
| `en_clock` | 2/2 | 16.54 → 16.58 | -0.2% | 39.9 → 40.0 | 252 → 285 | 1/2 |
| `en_sky` | 2/2 | 15.63 → 15.52 | 0.7% | 42.2 → 42.5 | 235 → 232 | 2/2 |
| `exclude` | 0/2 | 3.04 → 3.00 | 1.2% | 69.4 → 71.5 | 883 → 880 | 2/2 |
| `flagged` | 2/2 | 9.79 → 9.49 | 3.0% | 59.7 → 62.0 | 508 → 521 | 2/2 |
| `go_pool` | 2/2 | 11.67 → 11.39 | 2.4% | 57.3 → 58.6 | 250 → 237 | 2/2 |
| `ledger` | 2/2 | 5.58 → 5.28 | 5.3% | 94.1 → 100.4 | 491 → 488 | 2/2 |
| `locate` | 2/2 | 9.55 → 8.51 | 10.9% | 29.7 → 23.9 | 4641 → 4085 | 1/2 |
| `long` | 2/2 | 14.98 → 12.27 | 18.1% | 84.9 → 88.1 | 5769 → 4475 | 1/2 |
| `migration` | 2/2 | 14.27 → 13.52 | 5.3% | 57.8 → 60.8 | 686 → 633 | 2/2 |
| `py_cache` | 2/2 | 9.35 → 9.27 | 0.8% | 72.2 → 72.8 | 238 → 236 | 2/2 |
| `records` | 2/2 | 5.21 → 4.87 | 6.5% | 99.7 → 107.4 | 509 → 489 | 2/2 |
| `rename` | 2/2 | 7.10 → 6.72 | 5.4% | 90.6 → 96.2 | 556 → 541 | 2/2 |
| `ru_rail` | 2/2 | 15.70 → 15.43 | 1.7% | 42.2 → 42.9 | 271 → 260 | 2/2 |
| `rust_csv` | 2/2 | 10.12 → 9.97 | 1.5% | 67.3 → 67.7 | 302 → 254 | 2/2 |
| `schema` | 2/2 | 0.92 → 0.90 | 2.1% | 43.1 → 44.2 | 229 → 225 | 2/2 |
| `spot_04` | 0/2 | 0.56 → 0.55 | 1.6% | 17.5 → 17.6 | 220 → 215 | 1/2 |
| `spot_17` | 0/2 | 0.67 → 0.66 | 0.4% | 14.9 → 15.1 | 265 → 265 | 2/2 |
| `tool` | 2/2 | 2.86 → 2.70 | 5.6% | 72.3 → 74.6 | 880 → 814 | 2/2 |
| `tools` | 0/2 | 3.80 → 3.80 | -0.0% | 73.8 → 74.1 | 860 → 862 | 1/2 |
| `ts_queue` | 2/2 | 12.78 → 12.79 | -0.1% | 52.0 → 52.2 | 235 → 267 | 1/2 |

</details>
<!-- /schedule-table -->

## Uncertainty and longer inputs

<!-- schedule-extra -->
| Model | Decode gain, 95% | Time saved, 95% | Extra 7, s | Passed | All 63, s |
| :-- | --: | --: | --: | --: | --: |
| [DeepSeek V4.1 Flash](depth/deepseek.json) | 2.16% [1.30% … 3.29%] | 3.68% [1.80% … 6.34%] | 81.43 → 80.47 | 7/7 | 302.14 → 293.06 |
<!-- /schedule-extra -->

The 95% percentile intervals use 10,000 bootstrap samples of the 28 task names. Each draw keeps both orders together. Intervals describe sensitivity to the task mix on this machine pair. Seven longer, reasoning and sampling cases ran once per build after the first 28 and stay outside the intervals. All comparisons check text and reasoning hashes, token counts, number of calls, stop reasons and grades. Open-ended checks only require nonempty text without calls. A passing response can still be incomplete or contain incorrect code.

## Sampling and tools

We sent [26 requests](sdk.txt) and a [reversed set](sdkback.txt) with the other data seed, using a local C++ client. D sends the default SDK template choice with thinking disabled, L and H request low and high reasoning. These modes omit temperature, seed and tool choice and cap generation at 2,048 tokens. T keeps the original template options and omits temperature and seed. R sets a request seed but leaves temperature to the engine. A length stop is counted separately. These checks use synthetic documents and tool schemas. No commands from a model response are run.

<!-- schedule-sampling -->
| Model | Mode | Identical | Passed | Hit cap | Tokens | Decode, tok/s | Elapsed, s |
| :-- | :-- | --: | --: | --: | --: | --: | --: |
| [DeepSeek V4.1 Flash](sampling/deepseek.json) | D | 32/32 | 26/32 | 2 | 10496 | 59.97 → 61.04 | 191.23 → 188.11 |
| [DeepSeek V4.1 Flash](sampling/deepseek.json) | L | 6/6 | 6/6 | 0 | 1233 | 59.58 → 61.25 | 23.96 → 23.40 |
| [DeepSeek V4.1 Flash](sampling/deepseek.json) | H | 6/6 | 6/6 | 0 | 1245 | 59.05 → 61.26 | 24.37 → 23.76 |
| [DeepSeek V4.1 Flash](sampling/deepseek.json) | T | 4/4 | 4/4 | 0 | 887 | 71.10 → 72.52 | 14.85 → 14.62 |
| [DeepSeek V4.1 Flash](sampling/deepseek.json) | R | 4/4 | 4/4 | 0 | 406 | 72.82 → 73.40 | 7.58 → 7.61 |
| [DeepSeek V4.1 Flash](sampling/deepseek.json) | all | 52/52 | 46/52 | 2 | 14267 | 60.75 → 61.99 | 261.98 → 257.50 |
<!-- /schedule-sampling -->

In the sampling runs both ranks logged seven block sizes for B. These were 2, 3, 4, 5, 6, 9 and 16 in the first order and 2, 3, 4, 5, 6, 8 and 16 in the second. A did not log split transfers in these runs. This is a separate effect from extending the original greedy path.

Two isolated test builds control the initial random state for requests that omit it. They preserve the normal sampler and the explicit-seed branch. A regular installation uses the unmodified initializer. Agreement on two streams does not establish equality of the entire distribution.

## API retest

All 72 results matched within each pair. The rates and first-token latencies are medians over 20 responses of 320 tokens. In the first comparison of A and B, A ran first. Four smoke requests and 48 checks were scored separately. Compare the builds within each row. [Original and A](previous/deepseek-v41-flash.json) and [A and B](../paired-load/previous/deepseek-v41-flash.json) ran at different times.

The third row retests B against [B with shared SSD reads](../field-transfer/previous/deepseek-v41-flash.json). Startup is measured separately. The order comparison below refers to A and B before that change.

The fourth row compares the shared loader to the [same build with field predictions](../repeated-edits/previous/deepseek-v41-flash.json).

The fifth row adds [repeated edit prediction](../edit-cursor/previous/deepseek-v41-flash.json) to the field predictor.

<!-- schedule-api -->
| Build pair | API, tok/s | Change | First token, ms | Smoke | Checks |
|---|---:|---:|---:|---:|---:|
| Original → A | 43.15 → 43.20 | +0.13% | 244.4 → 245.1 | 3/4 | 39/48 |
| A → B | 43.18 → 42.84 | -0.78% | 250.2 → 244.4 | 3/4 | 39/48 |
| B → shared reads | 42.85 → 42.82 | -0.07% | 245.3 → 247.3 | 3/4 | 39/48 |
| Shared reads → field prediction | 43.20 → 42.92 | -0.64% | 246.2 → 247.0 | 3/4 | 39/48 |
| Field prediction → edits | 43.12 → 42.68 | -1.02% | 248.4 → 250.3 | 3/4 | 39/48 |
<!-- /schedule-api -->

### Checking both launch orders

In [the second round](previous/deepseek-reverse.json) B started first. All 72 requests matched across all four runs. Each cell below shows A → B regardless of run order. The AB values here come from the original 20-answer transfer test. The last row uses all 40 replies per build. Each sum includes first-token latency and ends at the last token. The pooled rate uses 319 intervals per reply and excludes first-token latency.

<!-- api-orders -->
| Run order | Responses per build | Median API, tok/s | Sum to token 320, s |
|---|---:|---:|---:|
| AB | 20 | 43.18 → 42.84 | 144.82 → 143.23 |
| BA | 20 | 42.82 → 43.06 | 143.74 → 143.01 |
| Both | 40 | 42.84 → 42.97 | 288.55 → 286.24 |

Pooled decode rate change 0.76% [0.02% … 1.70%]. Time saved 0.80% [0.08% … 1.70%].
<!-- /api-orders -->

The 95% intervals use 10,000 resamples of the ten distinct prompts. All repeats of a prompt stay together. This describes this set of prompts and two launch orders. It cannot establish the effect on every workload.

## Build and repeat

Start at the repository root on both Linux hosts. Follow [BUILD](../../docs/BUILD.md) and [RUN](../../docs/RUN.md) to prepare the C++ tools, links and weights first. Remove the later [startup change](../paired-load/) from both trees. For A, also reverse the block scheduling change. Keep the same `RANK`, `RAIL` and weight root as the [model example](../../models/deepseek-v41-flash/#run-it). Load and warm-up times are excluded.

~~~bash
set -eu
D="$PWD/experiments/block-schedule"
BIN="$PWD/native/build"
profile=deepseek41-q2-pair
for v in A B; do
    export SRC_DIR="$PWD/work/split-$v"
    export BUILD_DIR="$PWD/build/split-$v"
    "$BIN/prepare" --profile "$profile" --out "$SRC_DIR"
    g="$SRC_DIR/gufo-rx4"
    # Restore the original comparison by removing the later edit predictor on both builds.
    git -C "$g" apply --reverse --check "$D/../edit-cursor/deepseek.patch"
    git -C "$g" apply --reverse "$D/../edit-cursor/deepseek.patch"
    git -C "$g" apply --reverse --check "$D/../repeated-edits/deepseek.patch"
    git -C "$g" apply --reverse "$D/../repeated-edits/deepseek.patch"
    git -C "$g" apply --reverse --check "$D/../field-transfer/deepseek.patch"
    git -C "$g" apply --reverse "$D/../field-transfer/deepseek.patch"
    git -C "$g" apply --reverse --check "$D/../paired-load/relay.patch"
    git -C "$g" apply --reverse "$D/../paired-load/relay.patch"
    if [ "$v" = A ]; then
        git -C "$g" apply --reverse --check "$D/span.patch"
        git -C "$g" apply --reverse "$D/span.patch"
    else
        c++ -std=c++20 -O2 -pthread -I"$g/src/models/deepseek41flash/runtime" \
            "$D/check_span.cpp" -o "$SRC_DIR/check-span"
        "$SRC_DIR/check-span"
    fi
    bash tools/build.sh gufo-rx4
done
~~~

Start the same build on both machines for each pass. Run A then B for set 2659 and B then A for 5827. Use a fresh process for every pass.

~~~bash
v=A
"$BIN/pair" deepseek-v41-flash "$RANK" --root "$ROOT" --rail "$RAIL" \
    --build "$PWD/build/split-$v" --context 1048576 --read-slice 1 \
    --ds-width 2 --ds-ahead 4 --ds-split-ahead 2 --run
~~~

From a second shell on the first host set `PORT` to the server port. Send one of these two lines per launch.

~~~bash
probe=native/build/draft-probe
model=deepseek41-q2-pair
"$probe" "$PORT" "$model" deepseek 2659 $(cat experiments/block-schedule/broad.txt)
"$probe" "$PORT" "$model" deepseek 5827 $(cat experiments/verified-drafts/mirror.txt)
~~~

For the separate sampling comparison only, repeat the build in new directories with [1097](test-1097.patch) for the first order and [4169](test-4169.patch) for the reverse. Apply the same test patch with `git -C "$g" apply "$D/test-1097.patch"` or its 4169 counterpart to both A and B just before compilation. Keep these test binaries out of the serving profile. For T and R the probe preserves the per-task length limit. A real SDK process may send different context or tool descriptions.

~~~bash
native/build/paired-probe --check
native/build/paired-probe "$PORT" "$model" deepseek 2933 $(cat experiments/block-schedule/sdk.txt)
native/build/paired-probe "$PORT" "$model" deepseek 4729 $(cat experiments/block-schedule/sdkback.txt)
~~~
