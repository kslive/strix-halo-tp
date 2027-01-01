# How much time the full patch set saves

**[Русский](README.ru.md) · [Home](../../README.md) · [Experiments](../../LAB.md) · [Results](../../RESULTS.md) · [C++ & HIP](../../PATCHES.md)**

[Analysis code](results.hpp) · [Measurements](results/)

Each comparison uses the same two GPUs. **A** is the engine before the verified draft experiments. **B** is the [standard accelerated profile](../../PATCHES.md#patch-order-by-model). Both builds use the same weights, quantization and launch settings. We tested the [optional conversation history settings](../../PATCHES.md#conversation-history) separately.

We ran 28 tasks on A and then B. On the second pass we reversed task order and ran B then A. We changed the inputs for 14 tasks and repeated 14 requests exactly. That gives 56 comparisons on 42 distinct inputs per model. Each request ran alone at temperature zero. Timings exclude loading and warm-up.

All 448 pairs matched, including errors. We also checked the reasoning hash, finish reason, token count and number of tool calls. No input tokens came from the cache. We generated fresh data for the variable inputs. The task families appeared in earlier tests. The measurements apply to these decoding settings.

<picture>
  <source media="(max-width: 600px)" srcset="../../assets/engine-time-small-v008619b36490.svg">
  <img alt="End-to-end time for 56 paired requests per model. Dots show time saved and lines show the interval across tasks." src="../../assets/engine-time-vc2e796040c4e.svg" width="100%">
</picture>

## Reading the results

Token rate divides the total number of tokens by total decode time. Elapsed time includes prefill and streaming. Both metrics include failures. First-token latency is a median. Positive savings mean B took less time. Faster counts the individual requests that finished sooner on B.

To estimate sensitivity to the workload mix we drew 10,000 samples of 28 tasks with replacement. Each task carries both passes. The interval spans percentiles 2.5 to 97.5. [This calculation](../../native/src/schedule.cpp) does not measure clock drift or day-to-day variation. When the interval includes zero, the direction of the change depends on the tasks drawn.

<!-- engine-pairs -->
| Model | tok/s | Rate change | 95% interval | Total for 56 answers, s | Time saved | Passed |
|:--|--:|--:|--:|--:|--:|--:|
| [Muse Glimmer 1.5 30B](results/muse.json) | 42.33 → 88.04 | +107.96% | +29.00% … +242.50% | 359.91 → 205.37 | +42.94% | 48/56 |
| [Qwen3.8 27B](results/dense.json) | 53.31 → 56.78 | +6.52% | +1.19% … +16.05% | 328.59 → 314.80 | +4.20% | 42/56 |
| [Qwen3.8 Flash Next Q2](results/flash-q2.json) | 139.08 → 153.41 | +10.30% | +2.47% … +22.36% | 135.55 → 127.19 | +6.17% | 42/56 |
| [Qwen3.8 Flash Next Q4](results/flash-q4.json) | 118.19 → 132.55 | +12.15% | +3.53% … +26.14% | 152.00 → 140.56 | +7.53% | 47/56 |
| [Qwen4 35B A3B](results/a3b.json) | 201.77 → 225.40 | +11.71% | +4.63% … +23.06% | 95.52 → 88.62 | +7.22% | 45/56 |
| [Qwen4 35B Uncensored](results/uncensored.json) | 208.83 → 225.11 | +7.80% | +1.20% … +18.12% | 92.84 → 88.34 | +4.84% | 44/56 |
| [GLM-5.3 Flash](results/glm.json) | 44.68 → 47.25 | +5.77% | +0.95% … +12.96% | 345.73 → 328.10 | +5.10% | 47/56 |
| [DeepSeek V4.1 Flash](results/deepseek.json) | 57.22 → 61.55 | +7.57% | +2.75% … +14.84% | 224.23 → 208.83 | +6.87% | 44/56 |

### Launch order

| Model | Time saved AB | Time saved BA | 95% interval | Faster | First token, ms |
|:--|--:|--:|--:|--:|--:|
| Muse Glimmer 1.5 30B | +43.04% | +42.84% | +17.45% … +60.35% | 41/56 | 610.94 → 576.91 |
| Qwen3.8 27B | +4.41% | +3.99% | +0.62% … +9.77% | 32/56 | 552.47 → 537.71 |
| Qwen3.8 Flash Next Q2 | +6.74% | +5.59% | +1.66% … +12.37% | 41/56 | 359.18 → 365.59 |
| Qwen3.8 Flash Next Q4 | +7.76% | +7.29% | +2.44% … +14.71% | 42/56 | 302.29 → 318.94 |
| Qwen4 35B A3B | +8.05% | +6.38% | +3.16% … +13.05% | 43/56 | 202.04 → 197.07 |
| Qwen4 35B Uncensored | +6.01% | +3.62% | +0.89% … +10.45% | 36/56 | 201.61 → 191.48 |
| GLM-5.3 Flash | +4.76% | +5.44% | +1.64% … +9.65% | 28/56 | 1067.15 → 875.42 |
| DeepSeek V4.1 Flash | +8.74% | +4.93% | +2.94% … +11.52% | 46/56 | 460.12 → 485.66 |

### Which requests saved time?

Each column shows wall time saved. Negative values mean slower responses. Counts in parentheses are pairs per model. The last column gives the range of overall savings when leaving out one of the five groups at a time.

| Model | Prose and code (16) | Tool calls (12) | Data and edits (14) | Long inputs (4) | Short checks (10) | Excluding one group |
|:--|--:|--:|--:|--:|--:|--:|
| Muse Glimmer 1.5 30B | +0.15% | +81.24% | +2.28% | −0.20% | +0.97% | +0.44% … +61.77% |
| Qwen3.8 27B | −0.12% | +0.20% | +16.69% | −0.17% | −0.74% | −0.11% … +7.35% |
| Qwen3.8 Flash Next Q2 | +1.06% | +5.28% | +20.68% | +1.59% | −6.65% | +1.55% … +9.50% |
| Qwen3.8 Flash Next Q4 | +0.39% | +7.87% | +25.22% | +2.18% | +1.24% | +1.93% … +12.59% |
| Qwen4 35B A3B | +2.62% | +9.34% | +22.85% | +1.77% | +5.10% | +3.38% … +10.59% |
| Qwen4 35B Uncensored | −0.41% | +7.93% | +19.16% | +1.28% | +0.94% | +1.31% … +8.55% |
| GLM-5.3 Flash | −0.79% | +6.83% | +17.27% | +2.39% | −1.29% | +1.29% … +9.41% |
| DeepSeek V4.1 Flash | +0.62% | +2.93% | +17.17% | +15.49% | +0.54% | +3.33% … +12.82% |

### Repeatability and changed inputs

Each model saw 42 distinct inputs. We repeated 14 requests exactly and generated new data on the second pass for 14 other tasks. Each group has 28 A/B pairs. The last column compares outputs on identical requests across restarts. Every A/B pair matched within a pass. The groups cover different tasks, so this comparison cannot isolate the effect of repetition.

| Model | Time saved, repeated | Passed | Time saved, two inputs | Passed | Matched across restarts |
|:--|--:|--:|--:|--:|--:|
| Muse Glimmer 1.5 30B | +6.57% | 22/28 | +62.63% | 26/28 | 14/14 |
| Qwen3.8 27B | −0.15% | 24/28 | +7.72% | 18/28 | 14/14 |
| Qwen3.8 Flash Next Q2 | +0.79% | 24/28 | +10.13% | 18/28 | 14/14 |
| Qwen3.8 Flash Next Q4 | +0.45% | 24/28 | +13.10% | 23/28 | 14/14 |
| Qwen4 35B A3B | +2.84% | 22/28 | +10.95% | 23/28 | 14/14 |
| Qwen4 35B Uncensored | −0.19% | 22/28 | +9.02% | 22/28 | 14/14 |
| GLM-5.3 Flash | −0.61% | 22/28 | +9.87% | 25/28 | 14/14 |
| DeepSeek V4.1 Flash | +0.66% | 22/28 | +13.57% | 22/28 | 14/14 |
<!-- /engine-pairs -->

## Verify on CPU or repeat on two GPUs

[Build](../../docs/BUILD.md) · [Engine profiles and patches](../verified-drafts/README.md) · [Run](../../docs/RUN.md)

From the repository root, recompute the DeepSeek results without loading a model and verify all eight archives. To inspect another model, use its file from [results](results/).

```sh
native/build/compare-runs --archive experiments/engine-pairs/results/deepseek.json
native/build/check_engine_pairs
native/build/pages --check
```

On each host use fresh source and build directories. Run both builds from the root of the same commit.

~~~bash
set -eu
profile=deepseek41-q2-pair
native/build/prepare --profile "$profile" --before verified-drafts --out "$PWD/work/$profile-A"
native/build/prepare --profile "$profile" --out "$PWD/work/$profile-B"
for version in A B; do
  SRC_DIR="$PWD/work/$profile-$version" BUILD_DIR="$PWD/build/$profile-$version" bash tools/build.sh gufo-rx4
done
~~~

For a fresh measurement, build the original engine and the [patched profile](../verified-drafts/README.md). This example runs both DeepSeek builds on a test port in turn. Start the indicated build on both machines with an empty cache before each probe invocation. Shut it down after recording the log. Verification needs all four logs including their warm-ups. The summary excludes warm-ups.

```sh
suite=experiments/verified-drafts
model=deepseek41-q2-pair
probe=native/build/draft-probe
# A
"$probe" 8080 "$model" deepseek 10279 $(cat "$suite/study.txt") > a1.jsonl
# B
"$probe" 8080 "$model" deepseek 10279 $(cat "$suite/study.txt") > b1.jsonl
# B
"$probe" 8080 "$model" deepseek 63181 $(cat "$suite/mirror.txt") > b2.jsonl
# A
"$probe" 8080 "$model" deepseek 63181 $(cat "$suite/mirror.txt") > a2.jsonl
native/build/compare-runs "$model" 10279 63181 a1.jsonl b1.jsonl b2.jsonl a2.jsonl
```
