# Qwen4 35B · grouping rows for Q8 matrix products

**[Home](../../README.md) · [Experiments](../../LAB.md) · [Results](../../RESULTS.md) · [C++ & HIP](../../PATCHES.md)**

[The selector](#the-selector) · [Two-machine cost](#two-machine-cost) · [Reading the numbers](#reading-the-numbers) · [Where the time goes](#where-the-time-goes) · [Which rows switch](#which-rows-switch) · [Reproduce](#reproduce)

[Model](../../models/qwen4-35b-a3b/) · [Incremental HIP patch](rows.patch) · [Measurements](runs.json) · [Report](../../native/src/trials.cpp)

**The combined selector gained 0.69% in pooled decoding and won 10 of 20 requests.** Its result ranges from −0.04% to +1.78% when omitting one prompt at a time. Neither isolated change gained 0.5%. The evidence is too weak to switch the default.

![Qwen4 kernel comparisons](../../assets/qwen4-kernels.svg)

In this experiment we ran modes 0, 10, 11 and 12 in order. The [distribution of work across GPU blocks](../gufo-cover/) uses its own binary and independent matched controls. This set did not stack the two changes.

| Mode | Round | Median | Pooled | Code | Prose | Peak | TTFT, ms | Wins |
| ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| 0 | 1 | 120.77 | **124.77** | 177.23 | 104.20 | 215.72 | 75.4 | — |
| 10 | 1 | 119.20 | **125.62** | 182.27 | 104.06 | 209.06 | 75.2 | 10/20 |
| 11 | 1 | 118.86 | **125.10** | 180.37 | 103.88 | 219.20 | 69.5 | 14/20 |
| 12 | 1 | 119.83 | **125.31** | 179.79 | 104.25 | 209.20 | 68.7 | 11/20 |

| Mode | Round | Smoke | Direct | Thinking | Visible matches to first control |
| ---: | ---: | ---: | ---: | ---: | ---: |
| 0 | 1 | 3/4 | 6/24 | 21/24 | 75/75 |
| 10 | 1 | 3/4 | 6/24 | 21/24 | 75/75 |

The table includes every run with the full set of output checks. Across the complete sweep, **117/117** requests after the first control matched the corresponding reference outputs, including warm-ups.

## The selector

| Mode | Eligible projections |
| ---: | :-- |
| 0 | Baseline RX4 |
| 10 | Both families |
| 11 | Ordinary projections only |
| 12 | Gated projections only |

The first selector test covers both families. The other modes isolate each change. Each run uses the original weight format, vocabulary and draft, with the original transport kernels. Modes 1–9 are offline components and have no end-to-end results here.

## Two-machine cost

| Mode | Round | A, W | B, W | Pair, J/token | A, GiB | B, GiB | RX lost |
| ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| 0 | 1 | 116.9 | 110.3 | 1.869 | 17.08 | 17.04 | 0 |
| 10 | 1 | 118.7 | 111.3 | 1.879 | 17.01 | 16.97 | 0 |
| 11 | 1 | 118.3 | 109.8 | 1.869 | 16.94 | 17.02 | 0 |
| 12 | 1 | 117.9 | 110.1 | 1.866 | 16.96 | 17.03 | 0 |

These estimates use the APU power sensors during 20 requests, including time to first token. They exclude loading and warm-up. Each RDMA column includes both directions on that system. The counters cover the same transfers as seen from each end. [Sampling method, temperatures and limitations](../../bench/SENSORS.md)

## Reading the numbers

All model runs use two Radeon 8060S systems, the **standard** Qwen4-35B-A3B preset and a single stream. The [uncensored variant](../../models/qwen4-35b-a3b-uncensored/) has separate results. Each run starts a new pair of processes. The same [ten prompts](../../bench/prompts.json) run in forward and reverse order, with 320 generated tokens each.

The pooled rate divides the 6,380 inter-token intervals by the total time from first token to last. Code uses eight answers, English and Russian prose use twelve. TTFT is the median time to the first token. The [paired analysis](../../native/src/paired.cpp) compares identical prompt positions within a round. It combines each prompt's two times to count prompt wins. It also recomputes the gain after removing one prompt at a time.

The shorter runs cover speed and one warm-up. Full runs include four smoke checks, 24 direct and 24 thinking tasks, plus two additional warm-ups. Equality covers visible text and tool names and arguments, relative to the first control. Separate reasoning text was excluded. The public data contains match flags, with no raw prompts from users, completions or hashes.

![Timing deltas across the nine selected shape and batch combinations](../../assets/q8-rows.svg)

## Where the time goes

A Gufo RX4 trace recorded 19,560 dense Q8 kernel calls in the two-, three- and four-token groups below. Together those groups accounted for 13.276% of **summed GPU kernel time**. The trace groups by batch size, gating and row count. The input width is absent from the trace, so the small benchmarks use the dimensions of the model's actual projections. Concurrent kernels and communication mean a change in one group need not translate to the same change in wall time.

The [HIP patch](rows.patch) keeps the 32-lane reduction and the integer Q8 products. Each wave computes one or two output rows. With two rows the lanes can reuse activation loads. The compiler's order of floating-point multiplications matters for greedy decode. The gate and ordinary projection use different multiplication orders. The new path makes the first multiply and the subsequent fused multiply-add explicit to match the tested gfx1151 build.

| Component | Rows per wave | Waves per group | Loop unroll |
| ---: | ---: | ---: | ---: |
| 1 | 1 | 4 | 1 |
| 2 | 2 | 4 | 1 |
| 3 | 2 | 2 | 1 |
| 4 | 2 | 1 | 1 |
| 5 | 1 | 1 | 4 |
| 6 | 2 | 4 | 2 |

Components 7–9 instead specialize the existing 512-row paired gate kernel for 256 rows with factors 1, 2 and 4. We timed all nine candidates on the matching gate and 1–6 on the other shapes. Each point is the median of 15 or 21 rounds. Each round rotates the order, warms each kernel four times, then times 32 calls using HIP events. The inputs stay hot, which limits how well this predicts inference.

## Which rows switch

The selector uses a component only on shapes where both screening passes showed lower kernel time. Other shapes continue through the default path. All listed components cleared a 1% reduction in both screening passes. We repeated the complete selector test twice with nine rounds per shape. The table shows time saved by mode 10 relative to mode 0 in those two repeats. Positive numbers mean less GPU time.

| Tokens | Gate | Input | Rows | Component | Pass A | Pass B |
| ---: | :-- | ---: | ---: | ---: | ---: | ---: |
| 2 | No | 256 | 8192 | 4 | 4.99% | 4.91% |
| 2 | Yes | 2048 | 256 | 5 | 6.34% | 6.02% |
| 3 | No | 256 | 8192 | 4 | 2.37% | 1.55% |
| 3 | Yes | 2048 | 256 | 5 | 5.32% | 8.12% |
| 4 | No | 2048 | 6144 | 6 | 12.38% | 6.66% |
| 4 | No | 2048 | 4608 | 4 | 5.11% | 5.55% |
| 4 | No | 2048 | 2048 | 6 | 5.52% | 5.21% |
| 4 | No | 256 | 8192 | 4 | 3.24% | 3.28% |
| 4 | Yes | 2048 | 256 | 5 | 4.21% | 4.53% |

The component sweep checked **1,293,408** output values per pass. The selector checked **643,248** per pass including fallbacks. All comparisons on the tested GPU were bitwise exact. We also checked guard regions, padded strides and rejection of unsupported shapes. A separate run compiled both tests from this repository's [standalone harness](check.cpp) and rechecked the same totals. Verify with your compiler before relying on this result.

[kernels.json](kernels.json) holds per-shape rows in the order tokens, gate flag, input width, output rows, then median microseconds for the reference and the applicable candidates. The selector columns follow modes 0, 10, 11, 12. The trace entries contain [tokens, gated, output rows], calls, median microseconds and share of summed kernel time in percent.

## Reproduce

Use the [RX4 build environment](../../docs/BUILD.md) and [Qwen4 weights](../../models/qwen4-35b-a3b/weights.json) on each host. Each experiment has its own Gufo tree. The patch is incremental and the release presets stay unchanged.

~~~bash
native/build/prepare --out work/q8-rows gufo-rx4 muse
git -C work/q8-rows/gufo-rx4 apply --check "$PWD/experiments/q8-rows/rows.patch"
git -C work/q8-rows/gufo-rx4 apply "$PWD/experiments/q8-rows/rows.patch"
SRC_DIR="$PWD/work/q8-rows" BUILD_DIR="$PWD/build/q8-rows" bash tools/build.sh gufo-rx4
~~~

On an idle gfx1151 host, run the two numerical checks with the same ROCm installation used for the build. The harness compiles the original reference and the added kernel in one translation unit. Omit `--run` to compile only. [The C++ report](../../native/src/kernels.cpp) checks the stored timing and comparison data without a GPU.

~~~bash
export HIP_PATH="${ROCM_PATH:-/opt/rocm}"
export LD_LIBRARY_PATH="${ROCM_PATH:-/opt/rocm}/lib${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}"
build=(--source work/q8-rows/gufo-rx4 --build build/q8-rows/gufo-rx4)
native/build/report q8-rows check "${build[@]}" --sweep --run
native/build/report q8-rows check "${build[@]}" --run
native/build/report q8-rows kernels
~~~

Set up the two ranks, files, authentication and private transport described in [RUN](../../docs/RUN.md). Choose the same mode on both ranks. Use mode 0 for the control. Restart both processes between modes. The experimental launcher sets `STRIX_Q8_ROWS` and uses port 19561. The measured runs used a private authenticated tunnel for setup.

~~~bash
export MODEL=qwen4-35b-a3b MODE=10
args=(--root "$ROOT" --rail "$RAIL" --build "$PWD/build/q8-rows" --experimental-q8-rows "$MODE")
# A
native/build/launch "$MODEL" rank0 "${args[@]}" --run
# B once A is listening
native/build/launch "$MODEL" rank1 "${args[@]}" --run
~~~

For a speed-only run keep just the speed suite. Run the final command on any machine to inspect the published series. The local test harness checked equality using visible output and tool call fields before discarding them. The public stream script saves only measurements and verdicts.

~~~bash
OUT=$(mktemp -d "$ROOT/q8-rows-${MODE}.XXXXXX")
for suite in smoke speed quality; do
    native/build/bench --model "$MODEL" --family qwen --suite "$suite" --port 19561 \
      --out "$OUT/$suite.jsonl"
done
native/build/report q8-rows
~~~

Omit the alternate build path and the experimental flag to return to the regular RX4 command.
