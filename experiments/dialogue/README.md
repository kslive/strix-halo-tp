# Switching conversation branches

**[Русский](README.ru.md) · [Home](../../README.md) · [Experiments](../../LAB.md) · [Results](../../RESULTS.md) · [C++ & HIP](../../PATCHES.md)**

[Generation](../verified-drafts/) · [Run the test](#run-the-branch-test) · [Seven profiles](#initial-comparison-across-seven-profiles)

**One request at a time, temperature 0.** Both sides use the same weights, quantization and context capacity. The timer starts at dispatch and stops at the first visible text. Reasoning chunks do not stop the timer.

## Branch latency

The control keeps the live session. The [C++ launcher](../../native/src/launch.cpp) adds a bounded RAM cache on both hosts for the second run. Disk caching stays off. Each percentage compares elapsed time across 72 requests. The last line of each card compares the two builds at equal memory limits where available.

### Return to a branch with 1 GiB

- **DeepSeek V4.1 Flash** runs the same executable with two memory settings.
- **Muse Glimmer 1.5** also gets a [C++ patch](early-fork.patch) on the right. A separate comparison below holds the memory limit fixed.

### Flash Next with 2 GiB

Prepare the patched build with `--defer-short-turns`. For the equal-memory comparison, launch both builds with `--branch-cache 2` on each host. For the live-session baseline, launch the standard build with `--branch-cache off`.

The [early-edit check](early-fork.patch) used in Muse also applies here. A second patch controls when to copy a short continuation. It requires a checkpoint for a matching prefix up to 64 tokens behind the live context. Both hosts keep a single text session. No prompt, sampling setting or weight changes.

**Q2, Q4.** The engine keeps one pending copy. A direct continuation can reuse the live state and discard the copy. A branch switch requests a snapshot before replacing the slot, then repeats the lookup. The standard admission and memory checks still apply. When a switch replaces a deferred continuation, the cache gives the latest saved reply the retention priority of a branch point. The reply keeps its generated token identity. Later turns can replace it within the same budget. This also covers a short first reply when a matching prompt checkpoint exists.

| Quant | Preparation profile and patch | Read profile |
| :-- | :-- | :-- |
| Q2 | [`qwen-fast-pair`](keep-on-switch/keep-on-switch.patch) | `line6` |
| Q4 | [`qwen-quality-pair`](keep-on-switch/keep-on-switch.patch) | `width-fixed` |

<picture>
    <source media="(max-width: 600px)" srcset="../../assets/branch-time-small-v3b7a56b39199.svg">
    <img alt="Time to first text on branch returns and direct continuations, plus elapsed time for 72 requests with and without snapshots." src="../../assets/branch-time-v00a3ccf9338f.svg" width="100%">
</picture>

<!-- switch-table -->
| Model | Correct | Direct, ms | Return, ms | Hits on return | Total, s | Saved |
| :-- | --: | --: | --: | --: | --: | --: |
| [Muse Glimmer 1.5 30B](switches/muse.json) | 72/72 | 212.0 → 213.6 | 2903.5 → 222.0 | 27/27 | 114.65 → 43.75 | **61.8%** |
| [Qwen3.8 Flash Next Q2](switches/flash-q2.json) | 72/72 | 147.7 → 148.9 | 3231.1 → 183.6 | 27/27 | 120.34 → 40.40 | **66.4%** |
| [Qwen3.8 Flash Next Q4](switches/flash-q4.json) | 72/72 | 160.9 → 160.7 | 3253.2 → 196.1 | 27/27 | 122.86 → 42.15 | **65.7%** |
| [DeepSeek V4.1 Flash](switches/deepseek.json) | 72/72 | 167.6 → 169.1 | 1854.3 → 179.3 | 27/27 | 80.12 → 34.53 | **56.9%** |

**Separate ordinary API replay**

| Model | Matched | Generation, tok/s | New, ms | Repeat, ms | Total, s |
| :-- | --: | --: | --: | --: | --: |
| Muse Glimmer 1.5 30B | 62/62 | 43.68 → 44.08 | 399.4 → 399.4 | — | 118.81 → 119.04 |
| Qwen3.8 Flash Next Q2 | 72/72 | 91.76 → 92.80 | 185.5 → 202.3 | 181.4 → 6.9 | 105.14 → 103.36 |
| Qwen3.8 Flash Next Q4 | 72/72 | 77.04 → 76.96 | 177.7 → 195.0 | 178.4 → 6.7 | 118.81 → 117.17 |
| DeepSeek V4.1 Flash | 72/72 | 42.50 → 43.11 | 262.5 → 250.5 | 246.7 → 3.7 | 191.65 → 188.51 |

**Muse with the same cache · C++ only**

1 GiB per GPU and 64 hits on each build. All 72 responses matched. Elapsed time **47.20 → 43.79 s** (−7.22%).

| Order | All 36 requests, s | After the edit, s |
| :-- | --: | --: |
| Stock first | 23.65 → 21.87 | 4.265 → 2.647 |
| Patch first | 23.55 → 21.92 | 4.231 → 2.650 |

**Qwen3.8 Flash Next Q2 with the same cache · C++ only**

2 GiB per GPU. Both builds had 64 hits. All 72 responses matched.

| Time to first text | Stock, ms | Patched, ms |
| :-- | --: | --: |
| Direct, median | 162.1 | 148.5 |
| Direct, p90 | 169.2 | 164.7 |
| Return, median | 208.1 | 184.1 |
| New branch, median | 3159.5 | 3038.6 |

Elapsed time for all 72 requests **42.40 → 40.51 s**. A separate run of text, data and tool calls matched 56/56 responses. Correct in both builds 42/56. Elapsed time 127.17 → 128.93 s.

**Qwen3.8 Flash Next Q4 with the same cache · C++ only**

2 GiB per GPU. Both builds had 64 hits. All 72 responses matched.

| Time to first text | Stock, ms | Patched, ms |
| :-- | --: | --: |
| Direct, median | 172.3 | 159.4 |
| Direct, p90 | 179.9 | 176.7 |
| Return, median | 208.8 | 197.1 |
| New branch, median | 3122.0 | 3098.7 |

Elapsed time for all 72 requests **43.44 → 42.15 s**. A separate run of text, data and tool calls matched 56/56 responses. Correct in both builds 47/56. Elapsed time 141.18 → 142.49 s.
<!-- /switch-table -->

The first table reports median time to first text. The totals cover 37 direct continuations, 27 returns and eight new requests. A lookup against the source file checks each answer. The API table measures generation and time to first event on 320-token responses. All models receive ten new prompts. DeepSeek and Flash Next repeat them in reverse order. The new and repeated groups are separate because their latencies can move in opposite directions. Elapsed time includes four short checks and 48 quality tasks. Matching responses can include identical errors. The [main comparison](../../RESULTS.md) keeps the original settings.

**What changed in Muse.** After an early edit, the engine had to read almost the whole file again. It split the work into two passes to save a short shared prefix. The [new condition](split_cost.hpp) lets it process the text in a single pass. The two requests after an edit each saved about 1.6 seconds to first text. Capture counts stayed the same on the other 70 requests. A future switch may have to read that short prefix again.

### Run the branch test

1. For **DeepSeek**, build the [full profile](../../models/deepseek-v41-flash/README.md#accelerated-build) and switch between `--branch-cache off` and `--branch-cache 1` on both hosts. For **Muse**, prepare both builds below.
2. Restart both processes between runs. A process can retain conversation state across requests. Use this mode only where that is acceptable.
3. Set `PORT`, `MODEL` and `FAMILY` using the [profile table](#reproduce-the-comparison). Run from the repository root and exclude the warm-up row.

| Model | First order, cache off first | Reverse order, cache on first |
| :-- | :-- | :-- |
| DeepSeek | `ORDER=first SET=8161` | `ORDER=second SET=2551` |
| Muse | `ORDER=first SET=8779` | `ORDER=second SET=3331` |
| Flash Next | `ORDER=first SET=8779` | `ORDER=second SET=3331` |

For **Flash Next**, set `ROOT`, `RAIL` and `ROLE` using the [launch guide](../../docs/RUN.md). Run each variant in a fresh directory. Compare `VARIANT=stock CACHE=off` with `VARIANT=patched CACHE=2`. For the code-only check run the stock build again with `CACHE=2` and repeat the patched run. Keep both hosts in sync.

<details>
<summary>Flash Next Q2 · build and run on both hosts</summary>

~~~bash
set -eu
ID=qwen38-flash-next-q2
PROFILE=qwen-fast-pair
HINT=line6
VARIANT=patched
CACHE=2

case "$VARIANT:$CACHE" in
    stock:off|stock:2) opts=() ;;
    patched:2) opts=(--defer-short-turns) ;;
    *) exit 2 ;;
esac
export SRC_DIR="$PWD/work/$PROFILE-$VARIANT-$CACHE"
export BUILD_DIR="$PWD/build/$PROFILE-$VARIANT-$CACHE"
native/build/prepare --profile "$PROFILE" "${opts[@]}" --out "$SRC_DIR"
bash tools/build.sh gufo-rx4
native/build/launch "$ID" "$ROLE" --root "$ROOT" --rail "$RAIL" \
    --build "$BUILD_DIR" --read-ahead "$HINT" --branch-cache "$CACHE" --run
~~~

</details>

<details>
<summary>Flash Next Q4 · build and run on both hosts</summary>

~~~bash
set -eu
ID=qwen38-flash-next-q4
PROFILE=qwen-quality-pair
HINT=width-fixed
VARIANT=patched
CACHE=2

case "$VARIANT:$CACHE" in
    stock:off|stock:2) opts=() ;;
    patched:2) opts=(--defer-short-turns) ;;
    *) exit 2 ;;
esac
export SRC_DIR="$PWD/work/$PROFILE-$VARIANT-$CACHE"
export BUILD_DIR="$PWD/build/$PROFILE-$VARIANT-$CACHE"
native/build/prepare --profile "$PROFILE" "${opts[@]}" --out "$SRC_DIR"
bash tools/build.sh gufo-rx4
native/build/launch "$ID" "$ROLE" --root "$ROOT" --rail "$RAIL" \
    --build "$BUILD_DIR" --read-ahead "$HINT" --branch-cache "$CACHE" --run
~~~

</details>

<details>
<summary>Build both Muse variants and measure the C++ change separately</summary>

On each host [prepare the dependencies](../../docs/BUILD.md) and run the commands for `VARIANT=stock` and `VARIANT=patched` in new directories. Set `ROOT`, `RAIL` and `ROLE` as in the [launch guide](../../docs/RUN.md). The main comparison uses `CACHE=off` on stock and `CACHE=1` on the patch. To isolate the C++ change, set `CACHE=1` for both builds.

~~~bash
set -eu
VARIANT=patched
CACHE=1
export SRC_DIR="$PWD/work/glimmer-$VARIANT"
export BUILD_DIR="$PWD/build/glimmer-$VARIANT"
opts=()
if [ "$VARIANT" = patched ]; then
    opts+=(--defer-short-forks)
fi
native/build/prepare --profile glimmer-pair "${opts[@]}" --out "$SRC_DIR"
bash tools/build.sh gufo-rx4
native/build/launch muse-glimmer-15-30b "$ROLE" --root "$ROOT" --rail "$RAIL" \
    --build "$BUILD_DIR" --read-ahead stride-draft --branch-cache "$CACHE" --run
~~~

</details>

Set `ORDER` and `SET` from the table. For the separate API run, choose a fresh `OUT` path each time. This example starts with the first DeepSeek schedule.

~~~bash
ORDER=first SET=8161
native/build/draft-probe "$PORT" "$MODEL" "$FAMILY" "$SET" $(cat "experiments/dialogue/$ORDER.txt")
~~~

~~~bash
native/build/bench --port "$PORT" --model "$MODEL" --family "$FAMILY" --suite api --budget 0 --digests --out "$OUT"
~~~

**Decision rule.** From the initial screen we selected profiles with at least 20% lower total time and a threefold reduction in median branch latency. The new [generator](build_cases.hpp) creates three files and an edited copy with a one-line change. [first.txt](first.txt) and [second.txt](second.txt) fix the order. The client sends a canonical history each time, so one mistake cannot change the next request.

The [C++ check](../../native/src/branch_check.inc) requires matched outputs, at least 66 correct lookups, correct new and edited values and hits on at least 24 of 27 returns. Each run order has to save more than 20% overall. Median return latency must fall by a factor of three or more. Direct continuations may cost up to 5% more in median and total time, with a 15% limit on their 90th percentile. The limit on median new-request latency is 8%. The ordinary API replay requires matching outputs, at most 3% more time, at most 2% lower median stream rate and at most 15 ms extra to the median first event. The memory checks match the screening study. All timings exclude loading and warm-up.

**Flash Next controls.** Repeat the 20-request screen with the new build. At 2 GiB on both builds, require a reduction of at least 3% in median direct latency. Allow at most 5% more for its p90 and the median on new requests, 20% for median returns and 3% for elapsed time. On 56 [mixed requests](../engine-pairs/README.md) require both outputs to match the recorded response, including errors. Allow up to 3% more wall time and at most a 2% drop in aggregate decode rate. The equal-cache tables measure both C++ patches together.

## Initial comparison across seven profiles

These tables use the original binaries. Each “measurement only” label applies to the tested build and memory limit. The Flash Next patches above have a separate screen in their data files.

<picture>
    <source media="(max-width: 600px)" srcset="../../assets/dialogue-time-small-vc1d431e4edd5.svg">
    <img alt="Median wait for text across 9 direct replies and 5 changes of branch, with and without extra snapshots." src="../../assets/dialogue-time-v0d82d3bfe7fa.svg">
</picture>

<!-- dialog-table -->
| Model | GiB | Correct | Reuse | Direct, s | Branch, s | All 14, s |
| :-- | --: | --: | --: | --: | --: | --: |
| Muse Glimmer 1.5 30B | 2 | 20/20 | 9 → 14 | 0.213 → 0.220 | 3.183 → 0.229 | 0.229 → 0.221 |
| Qwen3.8 27B | 2 | 20/20 | 9 → 12 | 0.318 → 0.338 | 8.744 → 8.475 | 0.320 → 0.340 |
| Qwen3.8 Flash Next Q2 | 2 | 20/20 | 9 → 14 | 0.144 → 0.163 | 4.284 → 0.197 | 0.146 → 0.165 |
| Qwen3.8 Flash Next Q4 | 2 | 20/20 | 9 → 14 | 0.159 → 0.176 | 4.336 → 0.209 | 0.160 → 0.177 |
| Qwen4 35B A3B | 8 | 20/20 | 9 → 14 | 0.094 → 0.108 | 2.770 → 0.123 | 0.095 → 0.108 |
| Qwen4 35B Uncensored | 8 | 20/20 | 9 → 14 | 0.094 → 0.109 | 2.761 → 0.122 | 0.094 → 0.109 |
| DeepSeek V4.1 Flash | 2 | 20/20 | 9 → 14 | 0.162 → 0.164 | 2.403 → 0.165 | 0.165 → 0.164 |

| Model | New and changed, s | AB, s | BA, s | Total, s | Saved |
| :-- | --: | --: | --: | --: | --: |
| Muse Glimmer 1.5 30B | 4.377 → 4.395 | 25.37 → 18.12 | 22.35 → 17.97 | 47.72 → 36.09 | **24.4%** |
| Qwen3.8 27B | 8.447 → 8.624 | 56.01 → 47.73 | 47.59 → 39.69 | 103.61 → 87.42 | **15.6%** |
| Qwen3.8 Flash Next Q2 | 4.220 → 4.333 | 26.86 → 15.26 | 22.49 → 15.20 | 49.36 → 30.46 | **38.3%** |
| Qwen3.8 Flash Next Q4 | 4.262 → 4.419 | 27.23 → 15.44 | 22.96 → 15.46 | 50.18 → 30.90 | **38.4%** |
| Qwen4 35B A3B | 2.747 → 2.798 | 17.42 → 9.79 | 14.82 → 9.72 | 32.25 → 19.51 | **39.5%** |
| Qwen4 35B Uncensored | 2.730 → 2.794 | 17.38 → 9.68 | 14.61 → 9.79 | 31.99 → 19.47 | **39.1%** |
| DeepSeek V4.1 Flash | 2.356 → 2.396 | 17.98 → 9.87 | 13.91 → 10.74 | 31.89 → 20.60 | **35.4%** |
<!-- /dialog-table -->

Read each pair from left to right. A uses the live session alone. B adds RAM snapshots. **Reuse** counts follow-ups with at least one reused input token out of 14. The other columns of the first table show median seconds to visible text. Nine requests directly extend the preceding history. Five fork it or return to an older branch. The C++ reader checks the message prefixes to classify each case.

In the second table the first timing is the median for six new or corrected prompts. AB and BA give total seconds for each run order. Totals include all 20 turns, including errors. A process restart and one warm-up per run are outside the timer. The samples are small. A fast branch switch can reduce total time even if a typical direct reply takes longer.

## Why the first turn can cost more

The server still reads a new prompt and can spend additional time saving state. A hit restores some of that state on a later turn. Changing an early line can invalidate nearly the entire prefix. RAM limits apply per server process. Actual occupancy can be lower than the configured limit. No disk cache is requested.

A synthetic manifest has 384 invoice references. The client asks about different rows, switches lists, forks an earlier conversation and changes row 12 before asking for its new value. The next message includes a canonical reply, so a model error cannot change later input. The test compares response hashes, reasoning hashes, token counts, tool calls and finish reasons. It checks each reference separately. Identical answers can include identical mistakes.

The two settings produced matching responses for all published pairs. The timing gate for a new setting requires a reduction of more than 15% in median visible latency across all 14 follow-ups, more than 10% in total follow-up time, more than 8% in each order and more than 4% across all turns in each order. Rows marked “measurement only” show the trade-off and do not recommend changing the setting.

The comparison also requires all six new or corrected lookups to pass, at least 18 of 20 correct replies, no new swap writes, at least 6 GiB of system memory available and at least 3 GiB of GTT headroom per host. We sample memory before and after each batch, so peaks may differ. Reuse depends on traffic, branch depth and context size. Only enable snapshots when server memory can be retained across requests.

## Reproduce the comparison

<!-- profiles -->

| Profile | MODEL | FAMILY | GiB | Status | SET |
| :-- | :-- | :-- | --: | :-- | --: |
| [Qwen4 35B A3B](../../models/qwen4-35b-a3b/) | qwen4-gufo-pair | qwen | 8 | existing | 692 / 437 |
| [Qwen4 35B Uncensored](../../models/qwen4-35b-a3b-uncensored/) | qwen4-uncensored-pair | qwen | 8 | existing | 692 / 437 |
| [Qwen3.8 Flash Next Q4](../../models/qwen38-flash-next-q4/) | qwen-quality-pair | qwen | 2 | measurement only | 692 / 437 |
| [Qwen3.8 Flash Next Q2](../../models/qwen38-flash-next-q2/) | qwen-fast-pair | qwen | 2 | measurement only | 692 / 437 |
| [Qwen3.8 27B](../../models/qwen38-27b/) | qwen-27b-pair | qwen | 2 | measurement only | 692 / 437 |
| [DeepSeek V4.1 Flash](../../models/deepseek-v41-flash/) | deepseek41-q2-pair | deepseek | 2 | measurement only | 692 / 437 |
| [Muse Glimmer 1.5 30B](../../models/muse-glimmer-15-30b/) | glimmer-pair | muse | 2 | measurement only | 692 / 437 |

<!-- /profiles -->

**GLM 5.3 Flash.** The first control run completed all 10 requests. With a 2 GiB snapshot budget the test server dropped the fourth request at the first fork (`invalid sender`). Only complete comparisons appear in the tables and chart. Keep the default setting on this GLM 5.3 build.

Build the [native tools](../../docs/BUILD.md) and follow a linked profile for the engine on each host. Keep every other flag fixed. Replace the existing `--cache-ram-bytes` value on both ranks. For the control use `off` or `1` for GLM. For prefix reuse use `2147483648` (2 GiB) or `8589934592` (8 GiB), as listed. The 8 GiB profiles already support prefix reuse. Their comparison switches it off for the control.

Use the table above for `MODEL`, `FAMILY` and the two `SET` numbers. On the first station point `PORT` to the loopback server and start in the repository root. Start a fresh pair for each run. Run [chat.txt](chat.txt) first without snapshots and then with them. Run [again.txt](again.txt) with the second set first on then off. Preserve the order of the turns inside a file.

~~~bash
set -eu
ORDER=chat
native/build/draft-probe "$PORT" "$MODEL" "$FAMILY" "$SET" $(cat "experiments/dialogue/$ORDER.txt")
~~~

The [results](results/) include individual timings and memory readings. `native/build/pages --check` regenerates every request hash and checks both reports and the figures. The timing runs use only synthetic data.
