# Six draft lengths, one repeating cost

**[Home](../../README.md) · [Experiments](../../LAB.md) · [Archive](../../ARCHIVE.md) · [Models](../../MODELS.md)**

**Archived configuration.** See the [earlier measurements and limits](../../ARCHIVE.md).

[397B recipe](../../models/qwen35-397b-a17b/) · [DFlash policy](policy.patch) · [Graph reuse](graphs.patch) · [Requests](runs.json) · [Step timings](steps.csv) · [Check the numbers](../../native/src/graphs.cpp)

**Qwen3.5-397B-A17B · UD-IQ4_XS · 2 × MS-S1 MAX · single response · 262,144 configured context**

We tried choosing how many DFlash predictions to verify at every step. Varying that length meant repeatedly building the target graph. Keeping the graph and scheduler state for each width removed 678 rebuilds. All ten fixed-length responses got faster, with matching output digests and lengths across the two experimental runs.

![Median verification time by width after the number of draft tokens changed.](../../assets/dflash-graphs.svg)

## Would we switch?

The fixed three-token profile stays the default. The change below recovered much of the cost introduced by the experimental policy. Its **+42.24%** median gain is relative to that slow experiment.

| Two-host run | Median tok/s | Pooled tok/s | First token | Rebuilds |
| :-- | --: | --: | --: | --: |
| Six choices, shared graph for 1–5 | 16.63 | 17.32 | 832 ms | 773 |
| Same choices, separate state per width | **23.65** | **24.30** | 827 ms | **95** |
| Fixed 3, first pass of the released profile | 24.35 | 24.15 | 854 ms | — |

The first two runs used the ten public prompts once, with 320 generated tokens each. The third row is the first ten observations of a [previous run](../../models/qwen35-397b-a17b/measurements.json). Its full 20-prompt median was 24.82 tok/s. Timing alone does not establish a quality gain. These two experimental runs have no separate strict-answer or long-context result. CPU build work also overlapped part of the shared-graph run, so repeat both on an idle pair before drawing conclusions about small differences.

## How it works

1. **Draft six, verify a prefix.** The [policy](policy.patch) uses the product of successive candidate confidences to estimate how many draft tokens will survive. It discounts that product and divides the expected token count by an estimated cost for each width. It falls back to the full draft when scores are missing. The target model still makes the acceptance decision.
2. **Retain more state.** With the shared implementation only width six has its own scheduler. The [second patch](graphs.patch) keeps prefill separate, creates up to six additional schedulers on demand and retains the graph inputs, meta-backend tensor views and auxiliary graphs with their own lifetimes. Switching synchronizes the old and new schedulers before exchanging state. Extra graph state costs memory.
3. **Check the trace.** The 1,251 steps had the same proposal counts, checked lengths and accepted lengths in both runs. Five terminal steps were shortened by the output cap. We counted transitions between checked widths within a request. Each step records draft and verification times in microseconds. The latter includes everything between finishing the draft and receiving the acceptance result. Total verification time fell from 170.54 to 117.59 seconds.

## Reproduce

From the repository root, recompute the comparison offline with Python 3.11+.

```sh
native/build/report dflash-graphs
```

For the hardware experiment, use the [build prerequisites](../../docs/BUILD.md) and [two-host setup](../../docs/RUN.md). Keep the normal build separate. Prepare the following **fresh trees on the coordinator**. Both variants use the original two RPC ranks from the 397B recipe. Only the HTTP process loads the changed libraries.

```bash
exp="$PWD/experiments/dflash-graphs"
for mode in shared per-width; do
  export SRC_DIR="$PWD/work-$mode" BUILD_DIR="$PWD/build-$mode"
  native/build/prepare llama-qwen --out "$SRC_DIR"
  git -C "$SRC_DIR/llama-qwen" apply "$exp/policy.patch"
  if [ "$mode" = per-width ]; then
    git -C "$SRC_DIR/llama-qwen" apply "$exp/graphs.patch"
  fi
  bash tools/build.sh llama-qwen
done
unset SRC_DIR BUILD_DIR
```

Pass the following two extra arguments to the [397B HTTP command](../../docs/RUN.md) on A. The launcher checks the optional shared-library markers before starting. Use one variant at a time, restart the test processes between runs and keep the endpoints private.

| Variant | Extra arguments for HTTP only |
| :-- | :-- |
| Shared | `--build "$PWD/build-shared" --experimental-graphs shared` |
| Separate | `--build "$PWD/build-per-width" --experimental-graphs per-width` |

```sh
# Run once per mode, using a fresh filename
native/build/bench --model qwen35-397b-a17b --family qwen --suite speed --out speed.jsonl
```

The client performs two passes. Compare the first ten timed responses to this pilot. The launcher enables **MS166** and **MS118** diagnostic records on stderr. Keep full server logs private. The CSV contains only timings, widths, counters and the rebuild flag. The graph selection mechanism assumes a single active target context in the benchmark process. Keep other requests off the instance.
