# Qwen4 35B · how much should the side stream read?

**[Home](../../README.md) · [Experiments](../../LAB.md) · [Results](../../RESULTS.md) · [C++ & HIP](../../PATCHES.md)**

The RX4 executor can read projection weights into cache while another stream works. The prefetch kernel accounted for about 9.7% of summed GPU kernel time in a trace. Some of that work overlaps computation. Disabling it also changes the cache hit rate later in the step.

[Seven modes](prefetch.patch) change only the optional read on the TP cover path. The shared expert, reduction, MTP policy, quantization and model files are unchanged. Both nodes use the same test binary. **Mode 0** uses its original prefetch path. All comparisons below use that control from the same sweep.

| Mode | Side stream | Median tok/s | Pooled tok/s | First token, ms | Wins | Matching responses |
|---:|:---|---:|---:|---:|---:|---:|
| 0 | RX4 control | 118.97 | 125.32 | 76.3 | — | 75/75 |
| 1 | Off | 118.57 | 124.37 | 77.1 | 6/20 | 75/75 |
| 2 | Mixer only | 120.34 | 124.64 | 68.4 | 9/20 | 21/21 |
| 3 | Second range capped at 2 MiB | 120.40 | 125.45 | 69.0 | 9/20 | 21/21 |
| 4 | 8 blocks | 118.86 | 123.51 | 68.1 | 8/20 | 21/21 |
| 5 | 12 blocks | 117.18 | 122.43 | 68.8 | 5/20 | 21/21 |
| 6 | 4 blocks and cap at ≤3 tokens, else 8 blocks | 117.69 | 121.93 | 74.7 | 9/20 | 75/75 |

The largest change in pooled speed was a loss of 2.71% for the adaptive rule. The 2 MiB cap improved the median by **1.20%** and the pooled rate by **0.10%**, with nine wins out of twenty. All six alternatives matched their control responses, including the tool arguments where tested. One sweep cannot resolve a 0.10% effect. The regular preset keeps the RX4 setting.

## What counts as a match

Each speed series starts with a warm-up. Ten fixed prompts run in both directions with 320 generated tokens each. Wins compare the per-request decode rate at the same position. Median first-token latency is measured separately. Pooled throughput counts 6,380 inter-token intervals divided by their total duration. The fixed series has 6,400 output tokens.

Modes 0, 1 and 6 also ran the four smoke checks and two sets of 24 strict checks, with one warm-up per suite. All three passed tool use, schema and sorting, missed arithmetic and scored **6/24** direct and **21/24** with thinking. The other modes have speed data only. Counts in the final column include warm-ups.

For each request, the runner compared the digest of the visible answer and assembled tool calls, using the same JSON serialization on both runs. Reasoning text, timestamps and opaque call identifiers are outside this comparison. The [data](runs.json) retain equality flags, task names, timings and verdicts. The [report](../../native/src/trials.cpp) checks the workload, reconstructs the rates from timestamps and prints the table values. It cannot recompute the equality flags without the discarded response text.

## Run it on a separate build

Use the [build prerequisites](../../docs/BUILD.md) and [Qwen4 card](../../models/qwen4-35b-a3b/). From the repository root on both machines, use a fresh directory.

~~~bash
native/build/prepare --out work/prefetch gufo-rx4 muse
git -C work/prefetch/gufo-rx4 apply --check "$PWD/experiments/gufo-prefetch/prefetch.patch"
git -C work/prefetch/gufo-rx4 apply "$PWD/experiments/gufo-prefetch/prefetch.patch"
SRC_DIR="$PWD/work/prefetch" BUILD_DIR="$PWD/build/prefetch" bash tools/build.sh gufo-rx4
~~~

Set up the two ranks, files, authentication and private transport from [RUN](../../docs/RUN.md). Start both ranks with the same mode. The example runs the adaptive policy. Change the mode to 0 for the control. Restart both processes between modes.

~~~bash
export MODEL=qwen4-35b-a3b MODE=6
args=(--root "$ROOT" --rail "$RAIL" --build "$PWD/build/prefetch" --experimental-prefetch "$MODE")
# A
native/build/launch "$MODEL" rank0 "${args[@]}" --run
# B once A is listening
native/build/launch "$MODEL" rank1 "${args[@]}" --run
~~~

On A, use fresh filenames for each round. For a speed-only run, keep only the speed suite. Run the final command on any machine to inspect the published series.

~~~bash
for suite in smoke speed quality; do
    native/build/bench --model "$MODEL" --family qwen --suite "$suite" \
      --out "$ROOT/prefetch-$MODE-$suite.jsonl"
done
native/build/report gufo-prefetch
~~~

The launcher sets `STRIX_Q4_PREFETCH` for the experimental build. A stock binary cannot implement these switches. Return to the regular RX4 command by omitting the alternate build path and the flag.
