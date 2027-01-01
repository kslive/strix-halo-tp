# GLM-5.3 Flash · choosing a speculative prefix

**[Home](../../README.md) · [Experiments](../../LAB.md) · [Results](../../RESULTS.md) · [C++ & HIP](../../PATCHES.md)**

[Model and baseline](../../models/glm53-flash/) · [Engine diff](prefix.patch) · [Raw timings](runs.json) · [Check the numbers](../../native/src/trials.cpp)

**52.50 tok/s on one Python request, 33.30 across the same run.** Mode 3 made the most impressive single example. Mode 2 finished the initial mixed workload fastest at **34.56 tok/s**, just 0.65% ahead of the control. It won five of the ten prompt pairs.

![Pooled code, prose and mixed decode compared with the single fastest request for each policy](../../assets/glm-prefix.svg)

## Single-stream results

| Mode | Round | Median | Pooled | Code | Prose | Peak | First token, ms | Wins |
| ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| 0 | 1 | 34.52 | **34.34** | 42.03 | 30.60 | 47.32 | 660.2 | — |
| 1 | 1 | 32.17 | **34.07** | 41.96 | 30.27 | 49.29 | 668.4 | 12/20 |
| 2 | 1 | 34.20 | **34.56** | 43.47 | 30.41 | 50.36 | 647.2 | 10/20 |
| 3 | 1 | 33.23 | **33.30** | 39.78 | 30.03 | 52.50 | 664.7 | 6/20 |
| 4 | 1 | 34.70 | **34.05** | 40.81 | 30.66 | 47.21 | 653.0 | 7/20 |
| 5 | 1 | 33.94 | **34.51** | 41.29 | 31.11 | 48.07 | 657.1 | 12/20 |
| 2 | 2 | 34.16 | **34.40** | 43.21 | 30.29 | 50.15 | 648.9 | 11/20 |
| 0 | 2 | 34.34 | **34.25** | 41.75 | 30.59 | 47.41 | 663.1 | — |

**Keep the original policy.** Across both matched rounds the position-aware selector raised pooled speed from **34.29 to 34.48 tok/s (+0.54%)**. In the full repeat, one previously passing thinking check failed. On `think_spot_05` both control runs stopped normally at 710 tokens. The variant stopped at 117 and failed the check. None reached the limit of 1,024. The direct set and smoke verdicts matched. That trade is too small to justify changing the default.

All rates are output tokens per second. Each speed series uses the [same ten prompts](../../bench/prompts.json), forward then reverse, with 320 generated tokens each. Four prompts are code. Six are English or Russian prose. Pooled throughput divides 6,380 inter-token intervals by the sum of first-to-last-token times. The same calculation gives the code and prose rates on 8 and 12 responses. The first-token column is the median. Wins compare the same prompt and position to mode 0 **in the same round**.

| Mode | Round | Smoke | Direct | Thinking | Exact matches with first control |
| ---: | ---: | ---: | ---: | ---: | ---: |
| 0 | 1 | 2/4 | 11/24 | 21/24 | 75/75 |
| 2 | 2 | 2/4 | 11/24 | 20/24 | 56/75 |
| 0 | 2 | 2/4 | 11/24 | 21/24 | 75/75 |

Only the 3 full runs include the 52 output checks. Equality counts all requests including warm-ups. It compares visible text, tool names and arguments. Only the length of any separate reasoning field was recorded. Each series starts a fresh server. For the shorter runs we skipped smoke and quality, which also changes the initial state of the adaptive selector. The repeat uses the same suite order on both sides.

The trace covers **23,622 steps** across 8 speed suites. In the first control, 2,925 steps averaged 2.184 kept rows including the anchor. The target forward pass accounted for 84.10% of summed, instrumented step time. A change to draft length can help only if the extra accepted tokens justify the extra verification time.

## What the patch changes

Laguna drafts up to seven tokens at a time. The target model verifies the current anchor and a prefix of that draft in one forward pass. Every extra candidate takes time, even if a mismatch near the start means the engine discards the rest.

The [selector](prefix.patch) estimates the conditional probability of a match at each position. The probability of reaching a position is the product of those estimates up to that position. Summing the products gives the expected number of accepted draft tokens. Modes 1–4 subtract the extra time multiplied by the recent generation rate. Mode 5 maximizes expected tokens, including the anchor, per millisecond.

| Mode | How the engine chooses the last candidate |
| ---: | --- |
| 0 | Existing adaptive selector in the same patched binary |
| 1 | Apply the calibration for the first candidate to all positions |
| 2 | Separate calibrations for positions 1, 2–3 and 4–7 |
| 3 | Same as 2, with a 22% discount on the cost of checking extra candidates |
| 4 | Same as 2, charging 24% more for extra candidates |
| 5 | Divide expected output by estimated step time |

The initial timing sample covered 3,517 steps. From two to eight total rows the median durations were 54.98, 62.13, 68.16, 76.40, 82.05, 89.00 and 93.47 ms. The patch uses approximate costs and a more conservative 96.63 ms for eight rows. Calibration used 3,375 first-position observations and 2,590 and 643 observations conditional on reaching the later groups. [Calibration data](calibration.json) include the bin counts and rounded rates. Prompt types overlap with earlier tuning runs, so this is an engineering comparison on a familiar workload.

Only the number of proposals submitted in an eligible adaptive step changes. The model weights, candidate order and target verifier stay fixed. Different batch shapes can change rounding, after which greedy continuations can diverge. We compare exact response matches and check outcomes separately. A short spot check cannot establish general model quality.

## Reproduce

Use the [build dependencies](../../docs/BUILD.md) and [weight manifest](../../models/glm53-flash/weights.json) on each machine. Run from a fresh repository root. The patch applies on top of the prepared Laguna sources.

~~~bash
native/build/report glm-prefix check
native/build/report glm-prefix
native/build/prepare gufo muse laguna
git -C work/laguna apply --check "$PWD/experiments/glm-prefix/prefix.patch"
git -C work/laguna apply "$PWD/experiments/glm-prefix/prefix.patch"
bash tools/build.sh gufo
bash tools/build.sh laguna
~~~

Set up the two control sockets, model files and RDMA interface as described in [the GLM launch guide](../../docs/RUN.md#2b-glm-53-flash). Set `ROOT`, `RAIL` and the same `MODE` on both hosts. Start A, establish the socket forwards, then start B. For each new mode, stop both ranks cleanly and use fresh sockets. Keep the ports private.

~~~bash
export MODE=0  # 0 through 5
# A
native/build/launch glm53-flash rank0 --root "$ROOT" --rail "$RAIL" --experimental-glm-prefix "$MODE" --run
# B
native/build/launch glm53-flash rank1 --root "$ROOT" --rail "$RAIL" --experimental-glm-prefix "$MODE" --run
~~~

The experimental flag enables step timing and selects loopback port 19561. The initial reference used 8080. Our runs used a private authenticated tunnel for setup. The guide uses SSH, which may change timing. After both ranks are ready, in a separate terminal on A run the following. Choose a new output directory for each repeat. For speed-only rows, run just the speed suite.

~~~bash
OUT=$(mktemp -d "$ROOT/prefix-${MODE}.XXXXXX")
for SUITE in smoke speed quality; do
  native/build/bench --model glm53-flash --family glm --port 19561 \
    --suite "$SUITE" --out "$OUT/$SUITE.jsonl"
done
~~~

[The C++ check](../../native/src/kernel_check.cpp) extracts the selector from the diff and compiles [the test](check.cpp) with C++20. It runs 420,000 valid seeded cases across six policies, plus checks for invalid scores, rates, flags and empty input. [The C++ report](../../native/src/trials.cpp) recomputes the tables offline from [runs.json](runs.json). The stream tool records timings. Response equality in the published runs was computed locally before removing all output and hashes.

The timing rows in `runs.json` contain total width, number of steps, total rows kept including anchors, total proposal time, total forward time, total finish time and median end-to-end step time. Times are in microseconds. The window includes the speed warm-up. These counters measure internal work. Public decode rates use only the 20 timed responses, from first to last token.
