# Retired configurations

**[Русский](ARCHIVE.ru.md) · [Home](README.md) · [Setup](docs/README.md) · [Models](MODELS.md) · [C++ & HIP](PATCHES.md) · [Results](RESULTS.md) · [Experiments](LAB.md)**

These runs preserve the settings, source and limitations of older profiles. The main charts cover the eight [active profiles](MODELS.md).

## GLM-5.4

Repetition and tool-call failures limited this profile. A repeated edit can reuse much of its input. Use the fixed-length API median for ordinary generation. [Model and settings](models/glm54-pair/README.md) · [Measurements](models/glm54-pair/measurements.json) · [Engine patch](engines/llama-glm/engine.patch).

<!-- glm-api-result -->
**GLM-5.4 · LoopAware IQ2**. Both runs used the same weights on the same pair of GPUs. Medians across 20 answers of 320 tokens each were **7.55 → 10.31 tok/s** after the first token and **7.09 → 9.50 tok/s** including the prompt.

**New code** · Median across eight replies after the first token was 7.55 → **12.69 tok/s**.

**One repeated C++ edit** · 7.23 → **57.34 tok/s** after the first token. The model verified 1015 of 1047 output tokens from the input. The full request took 31.06 s. [C++ patch](experiments/verified-edits/sampled.patch) · [All edits](experiments/verified-edits/README.md)

Graded exercises · **76/91 → 75/91**. The new build fixed 1 error and introduced 2. This profile is experimental. [API comparison](experiments/paired-upload/README.md) · [Code, dialogue and history](experiments/decoding-loops/README.md)
<!-- /glm-api-result -->

[Loading and API](experiments/paired-upload/README.md) · [Long inputs](experiments/expert-tiles/README.md) · [Code edits](experiments/verified-edits/README.md) · [Records](experiments/record-drafts/README.md) · [History](experiments/loop-history/README.md) · [KV cache](experiments/hidden-kv/README.md) · [Repetition and tools](experiments/decoding-loops/README.md)

<details>
<summary>Startup, structured output and failures</summary>

<!-- glm-starts -->
Median time until the API responds, four fresh starts per setting. **Compact IQ1M** 180.00 → 110.30 s (−38.7%). **LoopAware IQ2** 218.00 → 133.60 s (−38.7%). All 24 paired checks returned the same output. Generation speed is reported separately.
<!-- /glm-starts -->

<!-- fields-intro -->
On 12 transformations the median decode rate was **15.51 → 52.49 tok/s**. Including input it was **13.95 → 38.75 tok/s**. The predictor passed 12/12 checks.
<!-- /fields-intro -->

<!-- glm-checks -->
**GLM-5.3 Flash** passed 15/21 in dialogue, 12/12 with prior reasoning, 5/6 on source code. Repetition was flagged in 0 of 39 exercises.
<!-- /glm-checks -->

</details>

## Earlier Vulkan profiles

<!-- archive -->
| Model | Quant | Window | One | Two | Gain | Pair TTFT |
| :-- | :-- | --: | --: | --: | --: | --: |
| [Qwen3.5-397B-A17B](models/qwen35-397b-a17b/) | UD-IQ4_XS | 256K | — | **24.82** | — | 833 ms |
| [MiniMax M3.1 Flash · pilot](models/minimax-m31-flash/) | UD-IQ3_S | 1,000,000 | — | **16.96** | — | 1,341 ms |

The 397B run at 260,842 input tokens delivered **11.94 tok/s**. Exact scores were 17/24 with direct answers and 24/24 with thinking. MiniMax used a different allowance.
<!-- /archive -->

## Qwen3.5 397B

Two builds on the **same pair** went from **22.37 to 24.82 tok/s (+10.95%)**. All 20 timed responses improved. The output digests and lengths matched for all 76 requests. [See the per-prompt comparison, source changes and the seven remaining standard-mode misses](models/qwen35-397b-a17b/#same-hardware-two-builds).

A separate [dense weight experiment](experiments/q397-dense/) changed 375 matrices. Pooled decode was **24.72 → 27.28 tok/s** with Q4_0. It was faster on 18/20 requests, with 0/20 identical outputs. Scores on the reasoning checks went from 24/24 to 22/24. The archive table reports the original weights.

The [router and draft comparison](experiments/q397-router/) tests BF16 router weights and a larger DFlash draft independently. With the original draft, BF16 gave **25.33 tok/s** pooled versus 24.72 for F32, with 24/24 reasoning checks passed. The router file preserves every weight value. Outputs matched on 2/20 timed prompts.

[397B DFlash graph reuse](experiments/dflash-graphs/) · We cut graph rebuilds from **773 to 95** across the same 1,251 decisions. The default fixed-length draft retains a higher median.

[397B dense kernels](experiments/q8-0/) · Unrolling two tiles cut time by 6.50% on a hot buffer. In a rotating bank of weights, that lead shrank to 0.60%.

[397B Vulkan experiments](experiments/iq3-s/) · Seven IQ3_S kernel variations passed the bitwise checks. The timing runs explain why the reference kernel stayed in use.

## MiniMax M3.1 Flash

The archive table uses the [latest DSpark repeat](models/minimax-m31-flash/) at **16.96 tok/s**. The first run below measured **16.82** with the same settings. The 20 timed responses matched across runs.[See which weights contribute to each step](models/minimax-m31-flash/#why-decode-is-still-expensive).

**DSpark won 19 of 20** on the same pair. Median speed went from **14.93 to 16.82 tok/s**. Combined APU energy went from **14.39 to 12.65 J/token**. Both configurations passed 10 of 24 strict questions at zero reasoning budget. [Compare each response and try either draft](models/minimax-m31-flash/#which-draft-to-use).

[**Switch off the draft and the result depends on the prompt.**](models/minimax-m31-flash/#does-drafting-actually-help) In a repeat against direct decoding, DSpark raised pooled speed from **16.28 to 20.75 tok/s** for code. On prose it fell from **16.24 to 15.69 tok/s**.

[![MiniMax M3.1 Flash. 10 to 24 exact answers on the same 24 prompts. Median first visible text moved from 1.53 to 2.78 seconds.](assets/minimax-budget.svg)](models/minimax-m31-flash/#reasoning-budget)

[MiniMax M3.1 Flash](models/minimax-m31-flash/#reasoning-budget) produced **16.82 tok/s** on 20 visible-only responses at zero reasoning budget. It missed all six code questions in a separate short test. A budget of 128 passed all six. [See the DSpark settings, source and trade-off](models/minimax-m31-flash/).

[MiniMax verification graphs](experiments/minimax-graphs/) · Reusing graphs raised pooled speed by **23.16%** at the same confidence cutoff. A fixed proposal limit of two still won the test.

## Engine changes

| Model | Source | Changes in the measured path |
| :-- | :-- | :-- |
| [Qwen3.5-397B-A17B](models/qwen35-397b-a17b/#what-changed) | [llama.cpp · Vulkan](engines/llama-qwen/engine.patch#L421) | Local expert reads, cached reductions, graph reuse and DFlash |
| [MiniMax M3.1 Flash · pilot](models/minimax-m31-flash/#what-changed) | [llama.cpp · Vulkan](engines/llama-minimax/engine.patch#L32) | Sharded attention heads, Q4_0 K/V and DSpark with two proposals |
