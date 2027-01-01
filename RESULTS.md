# Measured results

**[Русский](RESULTS.ru.md) · [Home](README.md) · [Setup](docs/README.md) · [Models](MODELS.md) · [C++ & HIP](PATCHES.md) · [Experiments](LAB.md) · [Archive](ARCHIVE.md)**

[API](#one-stream-on-two-machines) · [Latency](#response-time) · [Engine](#same-pair-different-builds) · [Quality](#long-context-and-quality) · [DeepSeek](#deepseek-at-two-context-sizes) · [Method](#method)

## One stream on two machines

The rates are **API medians in tok/s**, measured after the first token. The single-host reference comes from the earlier model runs. The pair uses the 320-token reference run. Both runs use the same fixed-length prompts for each comparable profile. Gain compares the two configurations using unrounded medians. DeepSeek has only a [two-station measurement](MODELS.md#deepseek-memory-on-two-stations).

<!-- results -->
| Model | Quant | Window | One | Two | Gain | Pair TTFT |
| :-- | :-- | --: | --: | --: | --: | --: |
| [Qwen4-35B-A3B Uncensored](models/qwen4-35b-a3b-uncensored/) | UD-Q4_K_XL | 1M | 104.66 | **128.16** | +22.46% | 68 ms |
| [Qwen4-35B-A3B](models/qwen4-35b-a3b/) | UD-Q4_K_XL | 1M | 101.32 | **123.84** | +22.22% | 67 ms |
| [Qwen3.8 Flash Next](models/qwen38-flash-next-q2/) | GSQ-RCO Q2_0 | 256K | 65.87 | **93.04** | +41.26% | 181 ms |
| [Qwen3.8 Flash Next](models/qwen38-flash-next-q4/) | UD-Q4_K_XL | 256K | 56.83 | **76.98** | +35.45% | 176 ms |
| [Muse Glimmer 1.5 30B](models/muse-glimmer-15-30b/) | INT4 | 1M | 31.33 | **43.81** | +39.83% | 396 ms |
| [DeepSeek V4.1 Flash 1214](models/deepseek-v41-flash/) | UD-Q2_K_XL | 1M | — | **42.68** | — | 250 ms |
| [GLM-5.3 Flash](models/glm53-flash/) | AJ-IQ2_XXS | 1M | 20.34 | **35.64** | +75.26% | 647 ms |
| [Qwen3.8-27B](models/qwen38-27b/) | UD-Q4_K_XL | 256K | 26.14 | **33.86** | +29.52% | 322 ms |
<!-- /results -->

The context column shows configured capacity. The last column gives the median time to the first token on the pair. Each model links to its settings and measurement files.

<!-- current-api -->
[API test and data](experiments/verified-drafts/api/) · The table uses the same 320-token test for each build. The [dialogue tests](experiments/dialogue/README.md#branch-latency) use 1 GiB per GPU for DeepSeek and Muse and 2 GiB for Flash Next. Muse and Flash Next also have a same-cache C++ comparison.
<!-- /current-api -->

## Response time

Both timestamps start at the request. The last token ends the timer. The client runs on the coordinator, so these numbers exclude the network path to a separate client.

<picture>
  <source media="(max-width: 600px)" srcset="assets/api-latency-small-v786d7e8243fe.svg">
  <img src="assets/api-latency-vaa19f479351d.svg" alt="Time to first token and total time for 320 tokens, by model." width="100%">
</picture>

For long chats, see [branch returns and direct continuations](experiments/dialogue/README.md#return-to-a-branch-with-1-gib). That trial allows repeated prompts to reuse snapshots. The table here retains the original cache setting for comparable measurements.

## Same pair, different builds

The [matched engine comparison](experiments/engine-pairs/README.md) keeps the weights and launch settings fixed. Each profile runs 28 tasks twice per build, reversing the build order on the second pass. The last column below divides all output tokens by total decode time reported by the engine. It covers code, tools and prose, including failed checks. See [the C++ patch guide](PATCHES.md) for the individual changes.

<details>
<summary>Compare API and engine rates side by side</summary>

<picture>
  <source media="(max-width: 600px)" srcset="assets/throughput-small-v087df43ed6d9.svg">
  <img src="assets/throughput-v82ac1286d94b.svg" alt="Side-by-side reference. Medians for API traffic and pooled engine rates for mixed tasks." width="100%">
</picture>

<!-- models -->
| Model · context | Single | Pair | Gain | Source | 56 requests · before → after |
| :-- | --: | --: | --: | :-- | --: |
| [Qwen4 35B Uncensored](models/qwen4-35b-a3b-uncensored/) · 1M | 104.66 | **128.16** | +22.46% | [Gufo](engines/gufo/engine.patch) · [size3](models/qwen4-35b-a3b-uncensored/#matched-engine-tests) | 208.83 → **225.11** |
| [Qwen4 35B A3B](models/qwen4-35b-a3b/) · 1M | 101.32 | **123.84** | +22.22% | [RX4](engines/gufo/rx4.patch) · [line8](models/qwen4-35b-a3b/#matched-engine-tests) | 201.77 → **225.40** |
| [Qwen3.8 Flash Next Q2](models/qwen38-flash-next-q2/) · 256K | 65.87 | **93.04** | +41.26% | [RX4](engines/gufo/rx4.patch) · [line6](models/qwen38-flash-next-q2/#matched-engine-tests) | 139.08 → **153.41** |
| [Qwen3.8 Flash Next Q4](models/qwen38-flash-next-q4/) · 256K | 56.83 | **76.98** | +35.45% | [RX4](engines/gufo/rx4.patch) · [width-fixed](models/qwen38-flash-next-q4/#matched-engine-tests) | 118.19 → **132.55** |
| [Muse Glimmer 1.5 30B](models/muse-glimmer-15-30b/) · 1M | 31.33 | **43.81** | +39.83% | [Muse](engines/muse/engine.patch) · [stride-draft](models/muse-glimmer-15-30b/#matched-engine-tests) | 42.33 → **88.04** |
| [DeepSeek V4.1 Flash](models/deepseek-v41-flash/) · 1M | — | **42.68** | — | [DSpark](experiments/deepseek-overlap/) | 57.22 → **61.55** |
| [GLM-5.3 Flash](models/glm53-flash/) · 1M | 20.34 | **35.64** | +75.26% | [Laguna](engines/laguna/engine.patch) · [read8](models/glm53-flash/#matched-engine-tests) | 44.68 → **47.25** |
| [Qwen3.8 27B](models/qwen38-27b/) · 256K | 26.14 | **33.86** | +29.52% | [Gufo](engines/gufo/engine.patch) · [both-full](models/qwen38-27b/#matched-engine-tests) | 53.31 → **56.78** |
<!-- /models -->

</details>

## Long context and quality

The long-input run measures decode near the configured limit. DeepSeek retrieved three records in a ten-token reply, so its speed is omitted from this comparison. The last two columns come from separate sets of 24 exact-match checks each. They measure arithmetic, code reading and structured output.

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
<!-- /quality -->

[DeepSeek retrieval](models/deepseek-v41-flash/retrieval.json) · [DeepSeek checks at 131K](models/deepseek-v41-flash/checks.json) · [Repair benchmark](experiments/repair/) · [Retired models](ARCHIVE.md)

## DeepSeek at two context sizes

<!-- deepseek -->
[Reference API test](experiments/verified-drafts/api/deepseek-v41-flash.json) · **42.68 tok/s** median across 20 responses, with a 1M window, temperature zero and reasoning off. Median time to the first token was 250 ms.

Pooled throughput reached **61.97** tok/s on code, **39.18** on prose and **45.94** overall. The 50 tok/s threshold was reached by 8 of 8 code replies and 0 of 12 prose replies.
<!-- /deepseek -->

<picture>
  <source media="(max-width: 600px)" srcset="assets/deepseek-1214-small-v9f1e3a6f5275.svg">
  <img src="assets/deepseek-1214-vff5f80defca0.svg" alt="DeepSeek Flash with code, prose and combined throughput." width="100%">
</picture>

### Original engine at 131K and 1M

These earlier measurements isolate the context size. Both used the same two hosts. The current [API series](experiments/verified-drafts/api/deepseek-v41-flash.json) uses the newer engine.

**131K context.** [DeepSeek 1214](models/deepseek-v41-flash/) reached **57.75 tok/s on code**, **35.12 on prose** and **41.65 overall** across twenty 320-token responses. Median speed was 38.98 tok/s. A [C++ loader change](experiments/deepseek-load/) cut mean startup from 158.80 to 67.70 s. [Raw timings](models/deepseek-v41-flash/speed.json) · [C++ reproduction tools](native/) · [Both ranks](models/deepseek-v41-flash/preset.json)

**[1M context](models/deepseek-v41-flash/speed-1m.json)** · **58.11 tok/s** on code, **34.90** on prose, **41.54** pooled. The same 20 short answers matched the 131K run. A separate [1,045,271-token retrieval test](models/deepseek-v41-flash/retrieval.json) recovered 3/3 records in order. It took **15 min 39 s** to start the answer.

## Method

- API speed uses one warm-up and [ten prompts](bench/prompts.json), first forward and then in reverse. Muse ran the reverse pass only. Each response contains 320 tokens at temperature zero.
- For each stream, divide 319 by the seconds from the first to the last token event. The API table takes the median of those rates. The pooled API rate divides all token intervals by their combined time.
- Speed prompts produce visible text with reasoning off. A fixed token budget measures decode speed. Task completion is graded separately.
- The standard quality run allows 112 tokens and thinking allows 1,024. Truncation and extra text fail the check.
- 256K means 262,144 tokens and 1M means 1,048,576. The pair uses two direct USB4 links and a separate network interface.

[Client and checks](native/) · [API reproduction](experiments/verified-drafts/api/README.md#repeat-the-chart-test) · [All experiments](LAB.md)
