# Measured results

[Overview](README.md) · [Recipes](MODELS.md) · [Results](RESULTS.md) · [Experiments](LAB.md) · [Archive](ARCHIVE.md)

## One stream on two machines

[![API medians and mixed-task throughput by model](assets/throughput-vc41ce862f753.svg)](README.md#models)

The table uses the API medians in the left column of the chart. The right column compares two builds on [56 requests](experiments/verified-drafts/) with both hosts active. For DeepSeek the [two runs](experiments/repeated-edits/results/deepseek.json) isolate [repeated edits](experiments/repeated-edits/). A dash means no comparable single-host result. The **Gain** column uses the full precision of both medians before rounding. See the [matched engine tests](experiments/read-ahead/) for comparisons with both hosts active on each side.

<!-- results -->
| Model | Quant | Window | One | Two | Gain | Pair TTFT |
| :-- | :-- | --: | --: | --: | --: | --: |
| [Qwen4-35B-A3B Uncensored](models/qwen4-35b-a3b-uncensored/) | UD-Q4_K_XL | 1M | 104.66 | **128.16** | +22.46% | 68 ms |
| [Qwen4-35B-A3B](models/qwen4-35b-a3b/) | UD-Q4_K_XL | 1M | 101.32 | **123.84** | +22.22% | 67 ms |
| [Qwen3.8 Flash Next](models/qwen38-flash-next-q2/) | GSQ-RCO Q2_0 | 256K | 65.87 | **93.04** | +41.26% | 181 ms |
| [Qwen3.8 Flash Next](models/qwen38-flash-next-q4/) | UD-Q4_K_XL | 256K | 56.83 | **76.98** | +35.45% | 176 ms |
| [Muse Glimmer 1.5 30B](models/muse-glimmer-15-30b/) | INT4 | 1M | 31.33 | **43.81** | +39.83% | 396 ms |
| [DeepSeek V4.1 Flash 1214](models/deepseek-v41-flash/) | UD-Q2_K_XL | 1M | — | **42.68** | — | 250 ms |
| [GLM-5.3 Flash](models/glm53-flash/) | AJ-IQ2_XXS | 1M | 20.34 | **35.64** | +75.28% | 641 ms |
| [Qwen3.8-27B](models/qwen38-27b/) | UD-Q4_K_XL | 256K | 26.14 | **33.97** | +29.95% | 320 ms |
| [GLM-5.4](models/glm54-pair/) | LoopAware IQ2 | 32K | — | **10.31** | — | 2,758 ms |
<!-- /results -->

TTFT is median time to the first token. The gain compares complete configurations. For draft, kernel and transport changes tested in isolation see [the experiments](LAB.md).

## Long context and quality

A separate run measures decode after a near-limit prompt. Standard and thinking use 24 short exact-match checks each. DeepSeek has a three-record retrieval run with a ten-token answer. Its retrieval timing is excluded from the 320-token column.

<!-- quality -->
| Pair | Input tokens | Long tok/s | Standard | Thinking |
| :-- | --: | --: | --: | --: |
| [Qwen4-35B-A3B Uncensored](models/qwen4-35b-a3b-uncensored/) · UD-Q4_K_XL | 1,045,294 | 84.55 | 8/24 | 22/24 |
| [Qwen4-35B-A3B](models/qwen4-35b-a3b/) · UD-Q4_K_XL | 1,045,294 | 89.58 | 6/24 | 21/24 |
| [Qwen3.8 Flash Next](models/qwen38-flash-next-q2/) · GSQ-RCO Q2_0 | 260,842 | 72.94 | 11/24 | 24/24 |
| [Qwen3.8 Flash Next](models/qwen38-flash-next-q4/) · UD-Q4_K_XL | 260,842 | 70.02 | 15/24 | 23/24 |
| [Muse Glimmer 1.5 30B](models/muse-glimmer-15-30b/) · INT4 | 1,045,426 | 12.12 | 11/24 | 24/24 |
| [DeepSeek V4.1 Flash 1214](models/deepseek-v41-flash/) · UD-Q2_K_XL | 1,045,271 | — | 15/24 | 24/24 |
| [GLM-5.3 Flash](models/glm53-flash/) · AJ-IQ2_XXS | 1,045,294 | 15.84 | 11/24 | 21/24 |
| [Qwen3.8-27B](models/qwen38-27b/) · UD-Q4_K_XL | 260,842 | 16.72 | 11/24 | 24/24 |
| [GLM-5.4](models/glm54-pair/) · LoopAware IQ2 | — | — | 13/24 | 22/24 |
<!-- /quality -->

[DeepSeek retrieval data](models/deepseek-v41-flash/retrieval.json) · [DeepSeek exact checks at 131K](models/deepseek-v41-flash/checks.json) · [Repair benchmark](experiments/repair/) · [397B and MiniMax results](ARCHIVE.md)

## DeepSeek at two context sizes

<!-- api-snapshot -->
[Deployed API](experiments/verified-drafts/api/deepseek-v41-flash.json) · **42.68 tok/s** median across 20 responses, with a 1M window, temperature zero and reasoning off. Median time to the first token was 250 ms.

Pooled throughput reached **61.97** tok/s on code, **39.18** on prose and **45.94** overall. The 50 tok/s threshold was reached by 8 of 8 code replies and 0 of 12 prose replies.
<!-- /api-snapshot -->

### Original engine at 131K and 1M

These earlier measurements isolate the context size. Both used the same two hosts. The current [API series](experiments/verified-drafts/api/deepseek-v41-flash.json) uses the newer engine.

**131K context.** [DeepSeek 1214](models/deepseek-v41-flash/) reached **57.75 tok/s on code**, **35.12 on prose** and **41.65 overall** across twenty 320-token responses. Median speed was 38.98 tok/s. A [C++ loader change](experiments/deepseek-load/) cut mean startup from 158.80 to 67.70 s. [Raw timings](models/deepseek-v41-flash/speed.json) · [C++ reproduction tools](native/) · [Both ranks](models/deepseek-v41-flash/preset.json)

**[1M context](models/deepseek-v41-flash/speed-1m.json)** · **58.11 tok/s** on code, **34.90** on prose, **41.54** pooled. The same 20 short answers matched the 131K run. A separate [1,045,271-token retrieval test](models/deepseek-v41-flash/retrieval.json) recovered 3/3 records in order. It took **15 min 39 s** to start the answer.

## Method

- One warm-up, then [ten fixed prompts](bench/prompts.json) in forward and reverse order. Muse used one reverse pass. Each timed request generated 320 tokens at temperature zero. First-token latency (TTFT) is measured separately.
- Decode rate is `(tokens - 1) / (last event - first event)`. The main table uses the median over requests. Pooled rate divides the sum of token intervals by the sum of decode times.
- All fixed-length streams in this table contained visible output and zero reasoning characters. These are decode measurements with a length cap. They do not measure task completion.
- Exact-match tests check arithmetic, code reading and structured output. Standard allows 112 tokens, thinking allows 1,024. Strict grading rejects extra text or truncation. These checks are a small regression suite.
- 256K means 262,144 tokens. 1M means 1,048,576. The pair uses two direct USB4 connections and a separate network interface. Each engine has its own communication path.

Rebuild the public summaries and validate the model list locally with [the C++ tools](native/).
