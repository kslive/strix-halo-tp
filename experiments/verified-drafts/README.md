# Verified drafts for tools and structured edits

**[Русский](README.ru.md) · [Home](../../README.md) · [Experiments](../../LAB.md) · [Results](../../RESULTS.md) · [C++ & HIP](../../PATCHES.md)**

<details>
<summary>On this page</summary>

- [What changed](#what-changed)
- [Results](#results)
- [Checks and limits](#checks-and-limits)
- [DeepSeek beyond 100k input tokens](#deepseek-beyond-100k-input-tokens)
- [Prepare the accelerated engines](#prepare-the-accelerated-engines)
- [Manual builds for this experiment](#manual-builds-for-this-experiment)
- [Compare two builds](#compare-two-builds)
- [Replay published results](#replay-published-results)

</details>

[Muse build](../../models/muse-glimmer-15-30b/)

This report preserves the first round. The [next DeepSeek round](../block-schedule/) uses its winning build as the control for a separate C++ patch. The preparation command below applies the full chain, including [shared weight reads](../paired-load/), [field prediction](../field-transfer/) and [repeated edits](../repeated-edits/). To build this first round, follow the manual recipe or use build A in the next report.

<!-- draft-summary -->
**Temperature 0** · One active request. Timings exclude loading and warm-up. These gains depend on decoding settings and the kind of request.

**Muse Glimmer** completed 10 successful tool requests in **27.38 s** instead of 137.12 s (5.01×). Over the entire suite, the time for 56 responses fell by **42.7%**. Every output matched the original, including 8 failed checks.

| Model | Passed | Total seconds on passing requests | Time saved | Decode tok/s |
| :-- | --: | --: | --: | --: |
| Muse Glimmer 1.5 30B | 48/56 | 304.46 → 194.88 | **36.0%** | 47.7 → 85.8 |
| Qwen3.8 27B | 42/56 | 286.22 → 275.96 | **3.6%** | 50.3 → 53.0 |
| Qwen3.8 Flash Next Q2 | 43/56 | 117.99 → 110.92 | **6.0%** | 131.0 → 144.7 |
| Qwen3.8 Flash Next Q4 | 47/56 | 146.27 → 135.57 | **7.3%** | 118.2 → 131.5 |
| Qwen4 35B A3B | 46/56 | 86.93 → 81.02 | **6.8%** | 195.1 → 216.9 |
| Qwen4 35B Uncensored | 44/56 | 82.31 → 77.20 | **6.2%** | 197.6 → 217.0 |
| GLM-5.3 Flash | 45/56 | 307.95 → 300.74 | **2.3%** | 43.1 → 44.4 |
| DeepSeek V4.1 Flash | 44/56 | 212.12 → 201.69 | **4.9%** | 55.7 → 58.7 |

Both builds produced identical responses in **448/448** comparisons, including failed checks. Each row uses that model’s own baseline.
<!-- /draft-summary -->

<picture>
    <source media="(max-width: 600px)" srcset="../../assets/draft-time-small-v14a91930160a.svg">
    <img alt="Time for tool calls on Muse and mean time per passing request for each model, before and after the C++ patches." src="../../assets/draft-time-vec8bf2bdc463.svg">
  </picture>

## What changed

### Muse Glimmer

Muse previously generated one token at a time whenever a grammar constrained the answer. In [this C++ patch](muse.patch), the two ranks can run their existing speculative decoder when both have the same grammar. The main model still verifies each proposed token. The change applies to one active sequence with greedy decoding. Sampling, log probabilities, penalties, explicit reasoning budgets and constraints unavailable on the peer keep the original path.

For ordinary prose and code without a tool schema, this change leaves generation alone. The gains depend on how much of a request uses the constrained path.

### Qwen

The model shows how it wants to write a record. The patch looks for the same transformation in two completed rows, then proposes fields from the next row. For example, it can reuse the order and whitespace of a JSON object when converting a table, or repeat a rename after the verified prefix confirms the edit. The proposal is local to the current step. The verifier still decides which tokens to emit. Ambiguous field matches fall back to the existing decoder.

This fast path requires a single active sequence at zero temperature. It skips log probabilities and explicit reasoning budgets. Tool arguments are ordinary draft tokens. The test client validates them without executing any tools.

### GLM-5.3 Flash

A recent assistant boundary limits where the field predictor searches. GLM compares its proposed sequence with the ordinary history match and verifies the selected sequence with the target model.

### DeepSeek V4.1 Flash

A structured continuation or a literal copy can extend the usual lookup. Only actual copies have a source cursor. For projected text the engine leaves that cursor alone, then uses the existing block verification and stop-token checks.

### Qwen3.8 27B

The dense Qwen engine uses its own tokenizer. A field prediction is capped at 32 tokens and must fit inside the current lookup window. A proposal that crosses a reserved token boundary is discarded. The normal verifier checks the remaining proposals.

## Results

The tables include all requests and failures. The chart includes only passing requests. Text and code must be nonempty and match the original output. The two long-input tasks and short questions with known answers appear separately in the tables.

<picture>
    <source media="(max-width: 600px)" srcset="../../assets/draft-mix-small-vb5af315aa9f6.svg">
    <img alt="Total seconds spent on passing tasks per model and request family, before and after the patch." src="../../assets/draft-mix-v01b43f2a94dc.svg">
</picture>

<!-- draft-table -->
### Muse Glimmer 1.5 30B

Paired responses **56/56**  ·  Passed in both builds **48/56**  ·  [Measurements](results/muse.json)

| Requests | Pass | Total seconds | Time saved | Decode tok/s | First event, ms | Faster |
| :-- | --: | --: | --: | --: | --: | --: |
| All responses | 48/56 | 359.17 → 205.74 | 42.7% | 43.1 → 89.2 | 593 → 592 | 38/56 |
| Original first | 24/28 | 179.56 → 102.74 | 42.8% | 43.1 → 89.4 | 598 → 589 | 18/28 |
| Patch first | 24/28 | 179.61 → 103.00 | 42.7% | 43.1 → 89.1 | 588 → 592 | 20/28 |
| Passed only | 48/48 | 304.46 → 194.88 | 36.0% | 47.7 → 85.8 | 613 → 616 | 33/48 |
| Tools, passed | 10/10 | 137.12 → 27.38 | 80.0% | 20.6 → 169.9 | 1522 → 1415 | 10/10 |
| Data and edits, passed | 14/14 | 26.66 → 26.80 | -0.5% | 221.3 → 219.7 | 756 → 745 | 8/14 |
| Open generation, nonempty | 16/16 | 108.88 → 108.94 | -0.1% | 49.9 → 49.9 | 396 → 401 | 10/16 |
| Long inputs | 4/4 | 29.89 → 29.85 | 0.1% | 144.0 → 148.1 | 6779 → 6760 | 2/4 |
| Short checks | 4/10 | 4.80 → 4.72 | 1.7% | 64.0 → 69.6 | 394 → 400 | 6/10 |

Same failures in both builds `calc` (2/2), `spot_04` (2/2), `spot_17` (2/2), `tools` (2/2).

<details>
<summary>Breakdown by prompt, including failures</summary>

| Task | Pass | Total seconds | Time saved | Decode tok/s | First event, ms | Faster |
| :-- | --: | --: | --: | --: | --: | --: |
| `array` | 2/2 | 2.60 → 2.53 | 2.7% | 208.2 → 213.0 | 602 → 583 | 2/2 |
| `batch` | 2/2 | 22.36 → 4.94 | 77.9% | 20.5 → 171.5 | 1562 → 1473 | 2/2 |
| `bundle` | 2/2 | 28.37 → 5.58 | 80.3% | 20.5 → 178.0 | 1584 → 1448 | 2/2 |
| `calc` | 0/2 | 0.95 → 0.95 | -0.2% | 11.6 → 14.5 | 389 → 407 | 0/2 |
| `caps` | 2/2 | 0.96 → 0.95 | 0.8% | 121.4 → 125.5 | 389 → 388 | 2/2 |
| `deliver` | 2/2 | 31.43 → 5.84 | 81.4% | 20.6 → 168.6 | 1385 → 1331 | 2/2 |
| `edit_py` | 2/2 | 3.81 → 3.82 | -0.1% | 221.3 → 226.9 | 772 → 801 | 1/2 |
| `en_city` | 2/2 | 20.07 → 20.08 | -0.1% | 33.2 → 33.2 | 385 → 397 | 1/2 |
| `en_clock` | 2/2 | 18.12 → 18.15 | -0.2% | 36.9 → 36.9 | 398 → 405 | 1/2 |
| `en_sky` | 2/2 | 14.84 → 14.88 | -0.3% | 45.7 → 45.5 | 410 → 401 | 1/2 |
| `exclude` | 2/2 | 43.31 → 7.42 | 82.9% | 20.7 → 173.6 | 1534 → 1437 | 2/2 |
| `flagged` | 2/2 | 4.60 → 4.60 | 0.0% | 224.5 → 220.9 | 778 → 753 | 1/2 |
| `go_pool` | 2/2 | 7.69 → 7.80 | -1.4% | 93.0 → 91.7 | 405 → 409 | 1/2 |
| `ledger` | 2/2 | 3.68 → 3.70 | -0.7% | 228.7 → 228.6 | 604 → 616 | 1/2 |
| `locate` | 2/2 | 12.40 → 12.47 | -0.5% | 21.8 → 19.3 | 6015 → 6025 | 0/2 |
| `long` | 2/2 | 17.49 → 17.39 | 0.6% | 163.1 → 172.1 | 7567 → 7578 | 2/2 |
| `migration` | 2/2 | 5.23 → 5.43 | -3.9% | 220.9 → 209.2 | 937 → 944 | 0/2 |
| `py_cache` | 2/2 | 7.85 → 7.86 | -0.1% | 90.6 → 90.9 | 395 → 406 | 1/2 |
| `records` | 2/2 | 2.93 → 2.92 | 0.5% | 221.0 → 225.2 | 603 → 611 | 2/2 |
| `rename` | 2/2 | 3.81 → 3.81 | 0.1% | 217.4 → 217.7 | 795 → 795 | 1/2 |
| `ru_rail` | 2/2 | 24.71 → 24.70 | 0.0% | 26.8 → 26.7 | 411 → 379 | 1/2 |
| `rust_csv` | 2/2 | 6.34 → 6.25 | 1.4% | 115.1 → 117.2 | 388 → 395 | 2/2 |
| `schema` | 2/2 | 0.96 → 0.96 | 0.2% | 133.4 → 172.4 | 381 → 402 | 1/2 |
| `spot_04` | 0/2 | 0.98 → 0.94 | 3.5% | 14.9 → 11.8 | 420 → 386 | 2/2 |
| `spot_17` | 0/2 | 0.95 → 0.91 | 4.3% | 12.5 → 14.0 | 395 → 383 | 1/2 |
| `tool` | 2/2 | 11.65 → 3.59 | 69.2% | 20.2 → 140.0 | 1403 → 1286 | 2/2 |
| `tools` | 0/2 | 51.83 → 8.05 | 84.5% | 20.6 → 176.4 | 1392 → 1362 | 2/2 |
| `ts_queue` | 2/2 | 9.25 → 9.21 | 0.4% | 75.5 → 76.3 | 384 → 409 | 2/2 |

</details>

### Qwen3.8 27B

Paired responses **56/56**  ·  Passed in both builds **42/56**  ·  [Measurements](results/dense.json)

| Requests | Pass | Total seconds | Time saved | Decode tok/s | First event, ms | Faster |
| :-- | --: | --: | --: | --: | --: | --: |
| All responses | 42/56 | 327.21 → 315.66 | 3.5% | 54.6 → 57.5 | 536 → 535 | 20/56 |
| Original first | 21/28 | 161.90 → 156.91 | 3.1% | 55.0 → 57.7 | 533 → 536 | 8/28 |
| Patch first | 21/28 | 165.31 → 158.75 | 4.0% | 54.1 → 57.2 | 536 → 535 | 12/28 |
| Passed only | 42/42 | 286.22 → 275.96 | 3.6% | 50.3 → 53.0 | 338 → 327 | 15/42 |
| Tools, passed | 6/6 | 18.58 → 18.35 | 1.3% | 76.0 → 77.2 | 1110 → 1112 | 2/6 |
| Data and edits, passed | 10/10 | 57.13 → 46.59 | 18.4% | 71.5 → 91.3 | 869 → 871 | 8/10 |
| Open generation, nonempty | 16/16 | 137.61 → 138.16 | -0.4% | 38.7 → 38.5 | 321 → 319 | 2/16 |
| Long inputs | 4/4 | 69.86 → 69.81 | 0.1% | 80.9 → 86.7 | 16006 → 16165 | 2/4 |
| Short checks | 6/10 | 5.02 → 5.05 | -0.5% | 31.2 → 30.3 | 320 → 318 | 2/10 |

Same failures in both builds `calc` (2/2), `deliver` (2/2), `exclude` (2/2), `flagged` (2/2), `ledger` (2/2), `spot_04` (2/2), `tools` (2/2).

<details>
<summary>Breakdown by prompt, including failures</summary>

| Task | Pass | Total seconds | Time saved | Decode tok/s | First event, ms | Faster |
| :-- | --: | --: | --: | --: | --: | --: |
| `array` | 2/2 | 6.34 → 6.00 | 5.4% | 88.5 → 94.6 | 513 → 513 | 2/2 |
| `batch` | 2/2 | 6.85 → 6.57 | 4.1% | 77.0 → 81.5 | 1121 → 1120 | 2/2 |
| `bundle` | 2/2 | 8.57 → 8.60 | -0.3% | 78.8 → 78.5 | 1135 → 1138 | 0/2 |
| `calc` | 0/2 | 0.99 → 1.00 | -1.2% | 11.5 → 11.1 | 322 → 322 | 1/2 |
| `caps` | 2/2 | 0.99 → 1.01 | -1.7% | 61.0 → 58.3 | 316 → 316 | 0/2 |
| `deliver` | 0/2 | 3.32 → 3.33 | -0.5% | 61.0 → 60.7 | 1054 → 1058 | 0/2 |
| `edit_py` | 2/2 | 9.65 → 8.98 | 6.9% | 89.2 → 96.8 | 928 → 900 | 2/2 |
| `en_city` | 2/2 | 22.37 → 22.42 | -0.2% | 29.5 → 29.4 | 321 → 321 | 0/2 |
| `en_clock` | 2/2 | 20.68 → 20.72 | -0.2% | 31.9 → 31.9 | 321 → 320 | 0/2 |
| `en_sky` | 2/2 | 18.18 → 18.34 | -0.9% | 36.5 → 36.2 | 320 → 319 | 0/2 |
| `exclude` | 0/2 | 3.43 → 3.45 | -0.6% | 58.5 → 57.8 | 1090 → 1097 | 0/2 |
| `flagged` | 0/2 | 15.28 → 14.81 | 3.1% | 89.5 → 92.8 | 896 → 896 | 2/2 |
| `go_pool` | 2/2 | 13.81 → 13.86 | -0.3% | 48.6 → 48.4 | 320 → 319 | 0/2 |
| `ledger` | 0/2 | 12.71 → 11.76 | 7.5% | 88.6 → 96.6 | 556 → 557 | 2/2 |
| `locate` | 2/2 | 30.09 → 30.15 | -0.2% | 31.6 → 31.6 | 14823 → 14855 | 1/2 |
| `long` | 2/2 | 39.77 → 39.66 | 0.3% | 84.8 → 91.5 | 17114 → 17261 | 1/2 |
| `migration` | 2/2 | 14.78 → 12.10 | 18.1% | 75.7 → 96.8 | 1251 → 1252 | 2/2 |
| `py_cache` | 2/2 | 10.71 → 10.81 | -0.9% | 63.6 → 62.9 | 319 → 318 | 0/2 |
| `records` | 2/2 | 13.81 → 6.78 | 50.9% | 40.4 → 96.4 | 847 → 847 | 2/2 |
| `rename` | 2/2 | 12.55 → 12.73 | -1.5% | 80.5 → 79.2 | 869 → 871 | 0/2 |
| `ru_rail` | 2/2 | 27.41 → 27.42 | -0.1% | 23.9 → 23.9 | 327 → 325 | 1/2 |
| `rust_csv` | 2/2 | 11.84 → 11.88 | -0.3% | 57.2 → 57.0 | 322 → 322 | 0/2 |
| `schema` | 2/2 | 1.19 → 1.18 | 1.2% | 41.7 → 40.5 | 332 → 317 | 1/2 |
| `spot_04` | 0/2 | 0.99 → 1.00 | -0.5% | 16.8 → 16.4 | 318 → 316 | 0/2 |
| `spot_17` | 2/2 | 0.85 → 0.85 | -0.4% | 10.0 → 9.8 | 323 → 323 | 0/2 |
| `tool` | 2/2 | 3.16 → 3.18 | -0.6% | 59.2 → 57.6 | 1046 → 1054 | 0/2 |
| `tools` | 0/2 | 4.26 → 4.35 | -2.0% | 57.7 → 55.7 | 1085 → 1088 | 0/2 |
| `ts_queue` | 2/2 | 12.62 → 12.73 | -0.9% | 53.4 → 52.9 | 317 → 317 | 1/2 |

</details>

### Qwen3.8 Flash Next Q2

Paired responses **56/56**  ·  Passed in both builds **43/56**  ·  [Measurements](results/flash-q2.json)

| Requests | Pass | Total seconds | Time saved | Decode tok/s | First event, ms | Faster |
| :-- | --: | --: | --: | --: | --: | --: |
| All responses | 43/56 | 135.93 → 127.37 | 6.3% | 139.6 → 154.8 | 357 → 349 | 45/56 |
| Original first | 22/28 | 67.88 → 63.59 | 6.3% | 139.8 → 155.5 | 365 → 348 | 26/28 |
| Patch first | 21/28 | 68.06 → 63.77 | 6.3% | 139.4 → 154.1 | 350 → 350 | 19/28 |
| Passed only | 43/43 | 117.99 → 110.92 | 6.0% | 131.0 → 144.7 | 207 → 199 | 36/43 |
| Tools, passed | 7/7 | 9.72 → 9.12 | 6.2% | 187.3 → 205.2 | 574 → 566 | 5/7 |
| Data and edits, passed | 10/10 | 19.36 → 13.89 | 28.3% | 197.2 → 311.3 | 394 → 386 | 10/10 |
| Open generation, nonempty | 16/16 | 53.33 → 52.80 | 1.0% | 101.6 → 102.6 | 181 → 180 | 13/16 |
| Long inputs | 4/4 | 34.13 → 33.60 | 1.6% | 184.3 → 238.3 | 8058 → 8026 | 4/4 |
| Short checks | 6/10 | 2.63 → 2.67 | -1.8% | 118.9 → 109.5 | 175 → 173 | 8/10 |

Same failures in both builds `calc` (2/2), `deliver` (2/2), `exclude` (1/2), `flagged` (2/2), `ledger` (2/2), `spot_04` (2/2), `tools` (2/2).

<details>
<summary>Breakdown by prompt, including failures</summary>

| Task | Pass | Total seconds | Time saved | Decode tok/s | First event, ms | Faster |
| :-- | --: | --: | --: | --: | --: | --: |
| `array` | 2/2 | 2.54 → 2.07 | 18.6% | 193.8 → 262.2 | 394 → 386 | 2/2 |
| `batch` | 2/2 | 2.98 → 2.52 | 15.3% | 187.6 → 241.2 | 576 → 574 | 2/2 |
| `bundle` | 2/2 | 3.64 → 3.63 | 0.2% | 197.3 → 197.7 | 600 → 600 | 1/2 |
| `calc` | 0/2 | 0.73 → 0.72 | 1.0% | 133.8 → 135.5 | 184 → 182 | 2/2 |
| `caps` | 2/2 | 0.47 → 0.46 | 0.9% | 162.8 → 162.6 | 165 → 163 | 2/2 |
| `deliver` | 0/2 | 1.73 → 1.58 | 8.5% | 168.9 → 184.7 | 528 → 492 | 2/2 |
| `edit_py` | 2/2 | 4.56 → 3.08 | 32.6% | 188.1 → 311.5 | 433 → 422 | 2/2 |
| `en_city` | 2/2 | 9.13 → 9.00 | 1.4% | 73.1 → 74.1 | 183 → 181 | 2/2 |
| `en_clock` | 2/2 | 7.64 → 7.60 | 0.6% | 88.0 → 88.5 | 185 → 182 | 2/2 |
| `en_sky` | 2/2 | 6.95 → 6.89 | 0.9% | 97.1 → 98.0 | 178 → 178 | 1/2 |
| `exclude` | 1/2 | 2.55 → 2.44 | 4.0% | 174.4 → 186.3 | 544 → 546 | 1/2 |
| `flagged` | 0/2 | 6.19 → 6.59 | -6.4% | 196.0 → 182.9 | 383 → 387 | 0/2 |
| `go_pool` | 2/2 | 5.27 → 5.16 | 2.1% | 130.5 → 133.4 | 181 → 178 | 2/2 |
| `ledger` | 0/2 | 6.45 → 4.73 | 26.7% | 192.1 → 299.1 | 549 → 644 | 2/2 |
| `locate` | 2/2 | 14.75 → 14.69 | 0.4% | 108.6 → 104.1 | 7310 → 7276 | 2/2 |
| `long` | 2/2 | 19.38 → 18.91 | 2.4% | 189.8 → 251.7 | 8793 → 8780 | 2/2 |
| `migration` | 2/2 | 6.36 → 4.07 | 36.0% | 173.9 → 324.2 | 505 → 601 | 2/2 |
| `py_cache` | 2/2 | 4.94 → 4.86 | 1.6% | 139.3 → 141.7 | 174 → 172 | 2/2 |
| `records` | 2/2 | 2.37 → 2.21 | 6.7% | 292.6 → 319.6 | 345 → 336 | 2/2 |
| `rename` | 2/2 | 3.53 → 2.46 | 30.2% | 199.0 → 319.2 | 370 → 362 | 2/2 |
| `ru_rail` | 2/2 | 9.98 → 9.92 | 0.6% | 66.8 → 67.2 | 202 → 199 | 1/2 |
| `rust_csv` | 2/2 | 4.35 → 4.36 | -0.2% | 161.1 → 160.6 | 187 → 185 | 1/2 |
| `schema` | 2/2 | 0.54 → 0.61 | -13.5% | 120.5 → 84.7 | 175 → 173 | 0/2 |
| `spot_04` | 0/2 | 0.46 → 0.45 | 2.1% | 51.9 → 52.0 | 169 → 164 | 2/2 |
| `spot_17` | 2/2 | 0.44 → 0.43 | 0.9% | 40.6 → 41.0 | 193 → 192 | 2/2 |
| `tool` | 2/2 | 1.31 → 1.28 | 2.5% | 157.4 → 159.8 | 465 → 451 | 1/2 |
| `tools` | 0/2 | 1.64 → 1.63 | 0.7% | 180.7 → 181.4 | 542 → 539 | 1/2 |
| `ts_queue` | 2/2 | 5.06 → 5.01 | 1.0% | 135.8 → 137.0 | 173 → 170 | 2/2 |

</details>

### Qwen3.8 Flash Next Q4

Paired responses **56/56**  ·  Passed in both builds **47/56**  ·  [Measurements](results/flash-q4.json)

| Requests | Pass | Total seconds | Time saved | Decode tok/s | First event, ms | Faster |
| :-- | --: | --: | --: | --: | --: | --: |
| All responses | 47/56 | 151.36 → 140.67 | 7.1% | 118.6 → 131.7 | 302 → 294 | 40/56 |
| Original first | 24/28 | 76.67 → 70.56 | 8.0% | 118.3 → 132.8 | 319 → 292 | 26/28 |
| Patch first | 23/28 | 74.70 → 70.12 | 6.1% | 118.9 → 130.5 | 296 → 294 | 14/28 |
| Passed only | 47/47 | 146.27 → 135.57 | 7.3% | 118.2 → 131.5 | 284 → 271 | 36/47 |
| Tools, passed | 7/7 | 10.82 → 9.72 | 10.2% | 158.0 → 183.7 | 587 → 576 | 5/7 |
| Data and edits, passed | 14/14 | 36.28 → 27.93 | 23.0% | 169.6 → 231.5 | 393 → 385 | 12/14 |
| Open generation, nonempty | 16/16 | 62.82 → 62.43 | 0.6% | 85.4 → 85.9 | 179 → 174 | 10/16 |
| Long inputs | 4/4 | 34.79 → 33.95 | 2.4% | 159.2 → 225.8 | 8145 → 8091 | 4/4 |
| Short checks | 6/10 | 2.42 → 2.38 | 1.4% | 93.2 → 93.9 | 174 → 170 | 8/10 |

Same failures in both builds `calc` (2/2), `deliver` (1/2), `exclude` (2/2), `spot_04` (2/2), `tools` (2/2).

<details>
<summary>Breakdown by prompt, including failures</summary>

| Task | Pass | Total seconds | Time saved | Decode tok/s | First event, ms | Faster |
| :-- | --: | --: | --: | --: | --: | --: |
| `array` | 2/2 | 2.60 → 1.89 | 27.3% | 166.4 → 251.5 | 278 → 268 | 2/2 |
| `batch` | 2/2 | 3.41 → 2.74 | 19.5% | 159.7 → 219.1 | 606 → 599 | 2/2 |
| `bundle` | 2/2 | 4.22 → 4.20 | 0.5% | 164.9 → 165.9 | 647 → 647 | 1/2 |
| `calc` | 0/2 | 0.41 → 0.41 | 0.6% | 75.8 → 76.0 | 176 → 175 | 1/2 |
| `caps` | 2/2 | 0.55 → 0.53 | 3.0% | 106.4 → 107.5 | 170 → 163 | 2/2 |
| `deliver` | 1/2 | 2.49 → 2.11 | 15.2% | 148.5 → 191.8 | 547 → 539 | 1/2 |
| `edit_py` | 2/2 | 5.30 → 3.15 | 40.6% | 158.4 → 308.3 | 457 → 448 | 2/2 |
| `en_city` | 2/2 | 10.10 → 10.01 | 0.9% | 65.7 → 66.3 | 181 → 177 | 1/2 |
| `en_clock` | 2/2 | 9.46 → 9.42 | 0.4% | 70.5 → 70.7 | 183 → 181 | 1/2 |
| `en_sky` | 2/2 | 8.05 → 8.01 | 0.5% | 83.2 → 83.6 | 177 → 174 | 1/2 |
| `exclude` | 0/2 | 1.61 → 1.62 | -0.6% | 143.2 → 141.9 | 586 → 590 | 0/2 |
| `flagged` | 2/2 | 7.83 → 8.34 | -6.5% | 171.2 → 159.5 | 412 → 410 | 0/2 |
| `go_pool` | 2/2 | 6.44 → 6.42 | 0.5% | 105.0 → 105.4 | 173 → 170 | 1/2 |
| `ledger` | 2/2 | 6.65 → 4.24 | 36.2% | 170.5 → 282.5 | 337 → 318 | 2/2 |
| `locate` | 2/2 | 14.94 → 14.86 | 0.5% | 103.3 → 103.0 | 7399 → 7362 | 2/2 |
| `long` | 2/2 | 19.85 → 19.09 | 3.8% | 162.9 → 237.4 | 8882 → 8828 | 2/2 |
| `migration` | 2/2 | 7.37 → 4.02 | 45.4% | 147.0 → 311.1 | 525 → 517 | 2/2 |
| `py_cache` | 2/2 | 6.40 → 6.33 | 1.0% | 105.9 → 106.7 | 173 → 166 | 2/2 |
| `records` | 2/2 | 2.48 → 2.27 | 8.6% | 273.0 → 306.9 | 358 → 349 | 2/2 |
| `rename` | 2/2 | 4.05 → 4.02 | 0.6% | 170.0 → 170.4 | 393 → 385 | 2/2 |
| `ru_rail` | 2/2 | 10.82 → 10.78 | 0.3% | 61.3 → 61.4 | 182 → 179 | 1/2 |
| `rust_csv` | 2/2 | 5.50 → 5.45 | 0.8% | 124.5 → 125.4 | 178 → 175 | 1/2 |
| `schema` | 2/2 | 0.59 → 0.59 | 1.1% | 114.2 → 115.6 | 172 → 170 | 2/2 |
| `spot_04` | 0/2 | 0.45 → 0.44 | 1.7% | 56.4 → 57.1 | 169 → 166 | 2/2 |
| `spot_17` | 2/2 | 0.42 → 0.42 | 0.4% | 37.0 → 35.8 | 184 → 182 | 1/2 |
| `tool` | 2/2 | 1.45 → 1.42 | 2.1% | 138.2 → 137.6 | 502 → 486 | 1/2 |
| `tools` | 0/2 | 1.88 → 1.88 | 0.1% | 146.8 → 146.1 | 584 → 580 | 1/2 |
| `ts_queue` | 2/2 | 6.05 → 6.00 | 0.8% | 112.0 → 112.9 | 168 → 164 | 2/2 |

</details>

### Qwen4 35B A3B

Paired responses **56/56**  ·  Passed in both builds **46/56**  ·  [Measurements](results/a3b.json)

| Requests | Pass | Total seconds | Time saved | Decode tok/s | First event, ms | Faster |
| :-- | --: | --: | --: | --: | --: | --: |
| All responses | 46/56 | 95.28 → 88.72 | 6.9% | 204.4 → 227.1 | 200 → 195 | 40/56 |
| Original first | 23/28 | 47.92 → 44.30 | 7.6% | 203.5 → 227.6 | 210 → 189 | 21/28 |
| Patch first | 23/28 | 47.36 → 44.42 | 6.2% | 205.4 → 226.6 | 200 → 195 | 19/28 |
| Passed only | 46/46 | 86.93 → 81.02 | 6.8% | 195.1 → 216.9 | 228 → 217 | 35/46 |
| Tools, passed | 12/12 | 11.29 → 9.83 | 12.9% | 307.1 → 368.3 | 319 → 315 | 12/12 |
| Data and edits, passed | 10/10 | 12.07 → 8.44 | 30.1% | 318.4 → 510.5 | 255 → 245 | 10/10 |
| Open generation, nonempty | 16/16 | 39.94 → 39.39 | 1.4% | 135.8 → 137.8 | 131 → 129 | 8/16 |
| Long inputs | 4/4 | 22.87 → 22.60 | 1.2% | 306.3 → 383.7 | 5392 → 5410 | 3/4 |
| Short checks | 4/10 | 2.74 → 2.69 | 1.8% | 156.1 → 161.1 | 135 → 135 | 5/10 |

Same failures in both builds `calc` (2/2), `flagged` (2/2), `ledger` (2/2), `spot_04` (2/2), `spot_17` (2/2).

<details>
<summary>Breakdown by prompt, including failures</summary>

| Task | Pass | Total seconds | Time saved | Decode tok/s | First event, ms | Faster |
| :-- | --: | --: | --: | --: | --: | --: |
| `array` | 2/2 | 1.53 → 1.16 | 24.6% | 293.5 → 428.9 | 179 → 174 | 2/2 |
| `batch` | 2/2 | 1.78 → 1.53 | 14.3% | 308.4 → 385.0 | 326 → 320 | 2/2 |
| `bundle` | 2/2 | 2.26 → 2.24 | 0.9% | 311.4 → 315.2 | 338 → 340 | 2/2 |
| `calc` | 0/2 | 0.33 → 0.33 | -1.5% | 92.3 → 83.2 | 134 → 134 | 1/2 |
| `caps` | 2/2 | 0.39 → 0.39 | -0.8% | 192.7 → 188.8 | 129 → 130 | 0/2 |
| `deliver` | 2/2 | 1.87 → 1.37 | 26.7% | 263.6 → 396.3 | 283 → 275 | 2/2 |
| `edit_py` | 2/2 | 2.88 → 1.90 | 34.3% | 300.4 → 518.5 | 277 → 270 | 2/2 |
| `en_city` | 2/2 | 6.23 → 5.99 | 3.9% | 107.6 → 112.0 | 133 → 130 | 2/2 |
| `en_clock` | 2/2 | 5.63 → 5.63 | 0.1% | 119.5 → 119.6 | 130 → 129 | 1/2 |
| `en_sky` | 2/2 | 5.53 → 5.55 | -0.4% | 121.9 → 121.6 | 130 → 135 | 0/2 |
| `exclude` | 2/2 | 2.03 → 1.86 | 8.1% | 319.6 → 359.9 | 337 → 338 | 2/2 |
| `flagged` | 0/2 | 3.35 → 3.75 | -11.9% | 328.1 → 286.4 | 280 → 278 | 0/2 |
| `go_pool` | 2/2 | 3.75 → 3.67 | 2.1% | 183.6 → 187.7 | 123 → 121 | 2/2 |
| `ledger` | 0/2 | 3.02 → 2.01 | 33.3% | 307.8 → 500.2 | 240 → 222 | 2/2 |
| `locate` | 2/2 | 9.95 → 9.93 | 0.2% | 126.3 → 139.8 | 4913 → 4909 | 1/2 |
| `long` | 2/2 | 12.92 → 12.67 | 1.9% | 325.4 → 413.4 | 5930 → 5916 | 2/2 |
| `migration` | 2/2 | 3.85 → 2.43 | 36.8% | 293.8 → 527.7 | 334 → 328 | 2/2 |
| `py_cache` | 2/2 | 4.04 → 3.82 | 5.6% | 169.6 → 180.7 | 126 → 129 | 2/2 |
| `records` | 2/2 | 1.49 → 1.39 | 6.5% | 482.4 → 523.8 | 231 → 222 | 2/2 |
| `rename` | 2/2 | 2.32 → 1.56 | 32.6% | 308.4 → 520.9 | 253 → 241 | 2/2 |
| `ru_rail` | 2/2 | 7.71 → 7.43 | 3.7% | 86.2 → 89.6 | 136 → 135 | 1/2 |
| `rust_csv` | 2/2 | 3.36 → 3.50 | -4.4% | 209.7 → 199.4 | 145 → 140 | 0/2 |
| `schema` | 2/2 | 0.37 → 0.37 | 1.1% | 304.9 → 311.8 | 133 → 131 | 2/2 |
| `spot_04` | 0/2 | 0.85 → 0.72 | 15.1% | 128.3 → 160.7 | 131 → 124 | 2/2 |
| `spot_17` | 0/2 | 0.80 → 0.88 | -9.4% | 158.1 → 138.3 | 149 → 152 | 0/2 |
| `tool` | 2/2 | 0.86 → 0.72 | 15.3% | 189.0 → 242.1 | 273 → 257 | 2/2 |
| `tools` | 2/2 | 2.50 → 2.11 | 15.5% | 350.4 → 428.7 | 315 → 307 | 2/2 |
| `ts_queue` | 2/2 | 3.69 → 3.81 | -3.2% | 187.5 → 181.2 | 129 → 130 | 0/2 |

</details>

### Qwen4 35B Uncensored

Paired responses **56/56**  ·  Passed in both builds **44/56**  ·  [Measurements](results/uncensored.json)

| Requests | Pass | Total seconds | Time saved | Decode tok/s | First event, ms | Faster |
| :-- | --: | --: | --: | --: | --: | --: |
| All responses | 44/56 | 91.79 → 86.01 | 6.3% | 208.2 → 228.8 | 198 → 195 | 41/56 |
| Original first | 22/28 | 46.08 → 42.80 | 7.1% | 206.8 → 230.7 | 207 → 190 | 24/28 |
| Patch first | 22/28 | 45.71 → 43.20 | 5.5% | 209.6 → 226.8 | 198 → 200 | 17/28 |
| Passed only | 44/44 | 82.31 → 77.20 | 6.2% | 197.6 → 217.0 | 198 → 200 | 34/44 |
| Tools, passed | 10/10 | 8.45 → 7.71 | 8.7% | 307.7 → 348.9 | 317 → 314 | 10/10 |
| Data and edits, passed | 10/10 | 12.15 → 8.41 | 30.8% | 322.5 → 515.0 | 252 → 247 | 10/10 |
| Open generation, nonempty | 16/16 | 37.98 → 37.79 | 0.5% | 143.3 → 144.0 | 133 → 133 | 8/16 |
| Long inputs | 4/4 | 22.98 → 22.55 | 1.9% | 279.5 → 388.9 | 5415 → 5385 | 4/4 |
| Short checks | 4/10 | 3.03 → 2.91 | 3.7% | 159.1 → 170.1 | 137 → 133 | 6/10 |

Same failures in both builds `calc` (2/2), `flagged` (2/2), `ledger` (2/2), `spot_04` (2/2), `spot_17` (2/2), `tools` (2/2).

<details>
<summary>Breakdown by prompt, including failures</summary>

| Task | Pass | Total seconds | Time saved | Decode tok/s | First event, ms | Faster |
| :-- | --: | --: | --: | --: | --: | --: |
| `array` | 2/2 | 1.46 → 1.15 | 21.4% | 311.4 → 434.6 | 177 → 176 | 2/2 |
| `batch` | 2/2 | 1.78 → 1.53 | 14.1% | 307.9 → 383.4 | 322 → 319 | 2/2 |
| `bundle` | 2/2 | 2.24 → 2.22 | 0.7% | 313.3 → 315.4 | 342 → 339 | 2/2 |
| `calc` | 0/2 | 0.68 → 0.61 | 11.0% | 158.3 → 195.6 | 132 → 134 | 2/2 |
| `caps` | 2/2 | 0.38 → 0.38 | 1.5% | 198.1 → 198.0 | 130 → 127 | 1/2 |
| `deliver` | 2/2 | 1.63 → 1.38 | 15.1% | 312.7 → 395.1 | 277 → 280 | 2/2 |
| `edit_py` | 2/2 | 3.19 → 1.89 | 40.9% | 288.7 → 520.6 | 386 → 269 | 2/2 |
| `en_city` | 2/2 | 5.74 → 5.68 | 1.1% | 117.3 → 118.5 | 134 → 130 | 1/2 |
| `en_clock` | 2/2 | 5.46 → 5.51 | -0.8% | 123.5 → 122.3 | 130 → 129 | 1/2 |
| `en_sky` | 2/2 | 5.30 → 5.17 | 2.4% | 127.6 → 130.9 | 132 → 131 | 2/2 |
| `exclude` | 2/2 | 2.04 → 1.87 | 8.2% | 317.3 → 356.6 | 336 → 338 | 2/2 |
| `flagged` | 0/2 | 3.44 → 3.67 | -6.5% | 317.1 → 294.2 | 278 → 279 | 0/2 |
| `go_pool` | 2/2 | 3.76 → 3.78 | -0.5% | 183.1 → 181.7 | 126 → 122 | 0/2 |
| `ledger` | 0/2 | 2.81 → 2.01 | 28.5% | 334.1 → 499.8 | 235 → 221 | 2/2 |
| `locate` | 2/2 | 9.93 → 9.88 | 0.5% | 129.5 → 147.0 | 4904 → 4886 | 2/2 |
| `long` | 2/2 | 13.05 → 12.67 | 2.9% | 293.4 → 417.2 | 5938 → 5919 | 2/2 |
| `migration` | 2/2 | 3.78 → 2.40 | 36.5% | 299.6 → 537.8 | 331 → 328 | 2/2 |
| `py_cache` | 2/2 | 3.47 → 3.37 | 2.7% | 200.6 → 207.4 | 130 → 135 | 1/2 |
| `records` | 2/2 | 1.50 → 1.40 | 6.7% | 476.0 → 523.9 | 229 → 225 | 2/2 |
| `rename` | 2/2 | 2.21 → 1.57 | 29.0% | 326.4 → 522.2 | 251 → 247 | 2/2 |
| `ru_rail` | 2/2 | 7.27 → 7.22 | 0.7% | 91.7 → 92.2 | 137 → 133 | 1/2 |
| `rust_csv` | 2/2 | 3.27 → 3.20 | 2.1% | 215.8 → 220.1 | 144 → 139 | 1/2 |
| `schema` | 2/2 | 0.37 → 0.37 | -0.0% | 307.6 → 304.6 | 132 → 131 | 1/2 |
| `spot_04` | 0/2 | 0.79 → 0.76 | 3.7% | 134.6 → 141.2 | 127 → 124 | 1/2 |
| `spot_17` | 0/2 | 0.80 → 0.80 | 0.5% | 149.4 → 150.9 | 145 → 146 | 1/2 |
| `tool` | 2/2 | 0.76 → 0.71 | 7.1% | 227.2 → 250.3 | 264 → 250 | 2/2 |
| `tools` | 0/2 | 0.96 → 0.96 | -0.4% | 290.0 → 288.4 | 314 → 314 | 1/2 |
| `ts_queue` | 2/2 | 3.72 → 3.86 | -3.8% | 186.3 → 178.4 | 133 → 128 | 1/2 |

</details>

### GLM-5.3 Flash

Paired responses **56/56**  ·  Passed in both builds **45/56**  ·  [Measurements](results/glm.json)

| Requests | Pass | Total seconds | Time saved | Decode tok/s | First event, ms | Faster |
| :-- | --: | --: | --: | --: | --: | --: |
| All responses | 45/56 | 347.25 → 335.12 | 3.5% | 44.3 → 46.4 | 1069 → 1055 | 44/56 |
| Original first | 22/28 | 174.10 → 167.63 | 3.7% | 44.5 → 46.6 | 1046 → 1022 | 24/28 |
| Patch first | 23/28 | 173.15 → 167.48 | 3.3% | 44.2 → 46.2 | 1080 → 1085 | 20/28 |
| Passed only | 45/45 | 307.95 → 300.74 | 2.3% | 43.1 → 44.4 | 1169 → 1169 | 35/45 |
| Tools, passed | 11/11 | 42.53 → 40.26 | 5.3% | 43.3 → 46.7 | 4432 → 3440 | 8/11 |
| Data and edits, passed | 10/10 | 52.95 → 49.57 | 6.4% | 62.1 → 67.2 | 1214 → 1204 | 7/10 |
| Open generation, nonempty | 16/16 | 146.93 → 147.03 | -0.1% | 37.1 → 37.0 | 666 → 648 | 12/16 |
| Long inputs | 4/4 | 62.75 → 61.10 | 2.6% | 47.6 → 60.4 | 14006 → 13956 | 4/4 |
| Short checks | 4/10 | 7.50 → 7.48 | 0.3% | 28.9 → 28.7 | 609 → 605 | 8/10 |

Same failures in both builds `calc` (2/2), `caps` (2/2), `exclude` (1/2), `flagged` (2/2), `ledger` (2/2), `spot_04` (2/2).

<details>
<summary>Breakdown by prompt, including failures</summary>

| Task | Pass | Total seconds | Time saved | Decode tok/s | First event, ms | Faster |
| :-- | --: | --: | --: | --: | --: | --: |
| `array` | 2/2 | 7.95 → 6.24 | 21.4% | 51.5 → 71.0 | 990 → 990 | 2/2 |
| `batch` | 2/2 | 8.88 → 6.84 | 23.1% | 38.9 → 56.7 | 4442 → 3418 | 2/2 |
| `bundle` | 2/2 | 9.97 → 9.94 | 0.3% | 44.6 → 44.6 | 4983 → 4967 | 2/2 |
| `calc` | 0/2 | 1.32 → 1.32 | -0.0% | 16.4 → 16.4 | 661 → 662 | 1/2 |
| `caps` | 0/2 | 2.17 → 2.17 | -0.0% | 20.2 → 20.1 | 584 → 583 | 1/2 |
| `deliver` | 2/2 | 6.61 → 6.51 | 1.5% | 44.5 → 45.3 | 3305 → 3256 | 1/2 |
| `edit_py` | 2/2 | 11.56 → 11.61 | -0.4% | 59.6 → 59.0 | 1263 → 1243 | 0/2 |
| `en_city` | 2/2 | 20.85 → 20.83 | 0.1% | 32.4 → 32.4 | 667 → 655 | 1/2 |
| `en_clock` | 2/2 | 20.40 → 20.34 | 0.3% | 33.3 → 33.3 | 650 → 610 | 2/2 |
| `en_sky` | 2/2 | 18.02 → 18.58 | -3.1% | 37.7 → 36.5 | 584 → 578 | 1/2 |
| `exclude` | 1/2 | 9.20 → 9.13 | 0.7% | 42.4 → 42.9 | 4599 → 4566 | 1/2 |
| `flagged` | 0/2 | 16.01 → 14.65 | 8.5% | 55.9 → 62.0 | 1210 → 1204 | 2/2 |
| `go_pool` | 2/2 | 18.42 → 18.16 | 1.4% | 36.9 → 37.5 | 705 → 708 | 2/2 |
| `ledger` | 0/2 | 13.62 → 10.16 | 25.5% | 56.2 → 79.8 | 1135 → 1117 | 2/2 |
| `locate` | 2/2 | 25.67 → 25.67 | 0.0% | 23.0 → 23.0 | 12665 → 12664 | 2/2 |
| `long` | 2/2 | 37.08 → 35.43 | 4.5% | 49.7 → 64.4 | 15484 → 15371 | 2/2 |
| `migration` | 2/2 | 17.31 → 15.63 | 9.7% | 54.3 → 60.9 | 1509 → 1460 | 2/2 |
| `py_cache` | 2/2 | 14.47 → 14.47 | -0.0% | 47.7 → 47.7 | 655 → 654 | 1/2 |
| `records` | 2/2 | 7.31 → 7.37 | -0.8% | 82.2 → 81.0 | 1191 → 1183 | 1/2 |
| `rename` | 2/2 | 8.83 → 8.72 | 1.2% | 76.6 → 77.7 | 1208 → 1203 | 2/2 |
| `ru_rail` | 2/2 | 22.76 → 22.85 | -0.4% | 29.5 → 29.4 | 656 → 648 | 1/2 |
| `rust_csv` | 2/2 | 15.63 → 15.53 | 0.6% | 44.4 → 44.4 | 739 → 695 | 2/2 |
| `schema` | 2/2 | 1.51 → 1.50 | 0.7% | 60.6 → 59.5 | 596 → 587 | 2/2 |
| `spot_04` | 0/2 | 1.22 → 1.21 | 0.7% | 18.2 → 18.3 | 609 → 605 | 2/2 |
| `spot_17` | 2/2 | 1.28 → 1.27 | 0.5% | 38.0 → 38.2 | 640 → 636 | 2/2 |
| `tool` | 2/2 | 3.60 → 3.54 | 1.6% | 29.2 → 29.5 | 1798 → 1770 | 2/2 |
| `tools` | 2/2 | 9.22 → 9.18 | 0.4% | 50.3 → 50.6 | 4609 → 4590 | 1/2 |
| `ts_queue` | 2/2 | 16.39 → 16.27 | 0.7% | 41.7 → 42.0 | 633 → 630 | 2/2 |

</details>

### DeepSeek V4.1 Flash

Paired responses **56/56**  ·  Passed in both builds **44/56**  ·  [Measurements](results/deepseek.json)

| Requests | Pass | Total seconds | Time saved | Decode tok/s | First event, ms | Faster |
| :-- | --: | --: | --: | --: | --: | --: |
| All responses | 44/56 | 224.39 → 214.02 | 4.6% | 56.1 → 59.0 | 463 → 442 | 38/56 |
| Original first | 22/28 | 114.60 → 107.73 | 6.0% | 55.3 → 58.2 | 510 → 440 | 18/28 |
| Patch first | 22/28 | 109.80 → 106.29 | 3.2% | 57.0 → 59.9 | 430 → 442 | 20/28 |
| Passed only | 44/44 | 212.12 → 201.69 | 4.9% | 55.7 → 58.7 | 463 → 442 | 30/44 |
| Tools, passed | 6/6 | 17.28 → 17.13 | 0.9% | 71.3 → 72.3 | 903 → 890 | 3/6 |
| Data and edits, passed | 14/14 | 58.38 → 51.42 | 11.9% | 69.4 → 78.6 | 532 → 506 | 11/14 |
| Open generation, nonempty | 16/16 | 113.16 → 110.52 | 2.3% | 47.0 → 48.1 | 247 → 244 | 9/16 |
| Long inputs | 4/4 | 21.64 → 20.99 | 3.0% | 65.8 → 81.5 | 4306 → 4432 | 3/4 |
| Short checks | 4/10 | 4.24 → 4.19 | 1.2% | 42.8 → 42.9 | 228 → 226 | 9/10 |

Same failures in both builds `calc` (2/2), `deliver` (2/2), `exclude` (2/2), `spot_04` (2/2), `spot_17` (2/2), `tools` (2/2).

<details>
<summary>Breakdown by prompt, including failures</summary>

| Task | Pass | Total seconds | Time saved | Decode tok/s | First event, ms | Faster |
| :-- | --: | --: | --: | --: | --: | --: |
| `array` | 2/2 | 4.89 → 4.02 | 17.6% | 71.9 → 92.3 | 412 → 429 | 2/2 |
| `batch` | 2/2 | 6.19 → 6.05 | 2.3% | 71.6 → 73.3 | 903 → 890 | 2/2 |
| `bundle` | 2/2 | 8.35 → 8.28 | 0.8% | 70.9 → 71.6 | 929 → 928 | 1/2 |
| `calc` | 0/2 | 1.36 → 1.34 | 1.2% | 39.8 → 39.9 | 252 → 244 | 2/2 |
| `caps` | 2/2 | 0.73 → 0.72 | 1.8% | 73.0 → 74.5 | 216 → 212 | 2/2 |
| `deliver` | 0/2 | 2.92 → 2.90 | 0.7% | 72.9 → 73.0 | 867 → 860 | 2/2 |
| `edit_py` | 2/2 | 10.92 → 7.41 | 32.1% | 55.2 → 85.6 | 578 → 556 | 2/2 |
| `en_city` | 2/2 | 18.86 → 18.40 | 2.5% | 34.9 → 35.8 | 252 → 248 | 2/2 |
| `en_clock` | 2/2 | 16.84 → 16.50 | 2.0% | 39.2 → 40.0 | 251 → 243 | 1/2 |
| `en_sky` | 2/2 | 15.49 → 15.81 | -2.1% | 42.6 → 41.7 | 239 → 231 | 0/2 |
| `exclude` | 0/2 | 3.03 → 3.11 | -2.5% | 68.9 → 66.2 | 881 → 884 | 1/2 |
| `flagged` | 2/2 | 8.50 → 8.69 | -2.2% | 67.8 → 66.2 | 503 → 506 | 1/2 |
| `go_pool` | 2/2 | 11.80 → 11.58 | 1.9% | 56.6 → 57.7 | 250 → 241 | 2/2 |
| `ledger` | 2/2 | 8.85 → 5.42 | 38.7% | 61.3 → 95.7 | 897 → 453 | 2/2 |
| `locate` | 2/2 | 8.45 → 8.49 | -0.5% | 23.4 → 29.8 | 4051 → 4110 | 1/2 |
| `long` | 2/2 | 13.20 → 12.50 | 5.3% | 69.3 → 85.5 | 4489 → 4541 | 2/2 |
| `migration` | 2/2 | 12.05 → 13.60 | -12.9% | 69.2 → 60.5 | 643 → 638 | 0/2 |
| `py_cache` | 2/2 | 9.33 → 9.51 | -1.9% | 72.3 → 71.4 | 238 → 271 | 0/2 |
| `records` | 2/2 | 5.19 → 5.11 | 1.5% | 99.7 → 101.1 | 498 → 487 | 2/2 |
| `rename` | 2/2 | 7.99 → 7.17 | 10.3% | 80.3 → 88.8 | 623 → 532 | 2/2 |
| `ru_rail` | 2/2 | 17.91 → 15.71 | 12.3% | 37.5 → 42.1 | 426 → 256 | 2/2 |
| `rust_csv` | 2/2 | 10.15 → 10.12 | 0.4% | 66.4 → 66.6 | 260 → 253 | 1/2 |
| `schema` | 2/2 | 0.93 → 0.92 | 0.3% | 42.8 → 42.6 | 228 → 226 | 2/2 |
| `spot_04` | 0/2 | 0.55 → 0.55 | 1.0% | 17.6 → 16.9 | 219 → 214 | 1/2 |
| `spot_17` | 0/2 | 0.67 → 0.66 | 1.8% | 14.9 → 15.2 | 266 → 262 | 2/2 |
| `tool` | 2/2 | 2.74 → 2.80 | -2.0% | 72.1 → 72.3 | 820 → 851 | 0/2 |
| `tools` | 0/2 | 3.74 → 3.77 | -0.9% | 75.3 → 74.3 | 857 → 861 | 0/2 |
| `ts_queue` | 2/2 | 12.77 → 12.90 | -1.0% | 52.1 → 51.5 | 237 → 230 | 1/2 |

</details>
<!-- /draft-table -->

<!-- draft-depth -->
### Additional checks with longer answers and inputs

The two builds matched on all **63** pairs. Both passed **62/63** checks. The main chart excludes this suite.

| Model | Passed | Total time, s | Time saved |
| :-- | --: | --: | --: |
| [Muse Glimmer 1.5 30B](depth/muse.json) | 7/7 | 98.03 → 98.84 | -0.83% |
| [Qwen3.8 27B](depth/dense.json) | 14/14 | 401.51 → 405.31 | -0.95% |
| [Qwen3.8 Flash Next Q2](depth/flash-q2.json) | 7/7 | 88.32 → 87.52 | 0.90% |
| [Qwen3.8 Flash Next Q4](depth/flash-q4.json) | 7/7 | 93.43 → 92.81 | 0.66% |
| [Qwen4 35B A3B](depth/a3b.json) | 7/7 | 60.11 → 59.26 | 1.41% |
| [Qwen4 35B Uncensored](depth/uncensored.json) | 7/7 | 60.98 → 59.61 | 2.24% |
| [GLM-5.3 Flash](depth/glm.json) | 6/7 | 189.02 → 187.09 | 1.02% |
| [DeepSeek V4.1 Flash](depth/deepseek.json) | 7/7 | 81.20 → 80.43 | 0.94% |

We ran [seven requests](depth.txt) in order on each build with no cached prompt tokens. The set includes Go code, Russian prose, reasoning, a lookup in 2,400 records and one sampled response at temperature 0.65 with seed 7157. A match for one seed does not compare the full sampling distributions.

These totals include failures and prompt processing. We tried the original first, then the patch. We repeated the 27B test in the opposite order with another data seed after seeing a slowdown. Small differences in single runs can be noise. The checks for free-form text require a nonempty answer and no tool calls. They do not establish that the generated program runs.
<!-- /draft-depth -->

Time includes the prompt, generation and loopback HTTP completion. Each row totals the same requests on both builds. A negative saving means a slowdown. The chart uses mean time per passing request. The table shows both orders including failures and breaks out requests passing in both builds. The first event is the median wait for the first streamed delta. A tool call can arrive as one buffered event.

Decode speed is total server-generated tokens divided by total server decode seconds. The API medians in the [main comparison](../../RESULTS.md) use different prompts and compare one host with two.

## Checks and limits

For Flash Q4 we reused the first set while tuning. An earlier prototype made overly long predictions for tables and took more time than the original. The second set changes the data and reverses the order. The results here describe the selected patch on synthetic tasks. Speedups can vary on other workloads.

- Each order uses a fresh process on both hosts for each build. Both start with one excluded warmup. We ran [28 tasks](study.txt) with the original first, then [the reverse order](mirror.txt) with a different data seed and the patch first. The fixed prose and code prompts repeat. Neither build reported a prompt cache hit.
- [The C++ client](../../native/cli/draft-probe.cpp) uses the [same test definitions](requests.hpp) for both builds. It verifies tool names, argument values and order. The suite also covers structured output, edits, retrieval, ordinary code and prose, and short graded questions. Open generation checks for a nonempty answer without tool calls. The comparison also verifies exact equality to the original. It does not evaluate the correctness of free-form code.
- [The verifier](../../native/src/drafts.cpp) rebuilds the request hash from the data seed and service alias. It requires identical text and tool digests, reasoning digests and lengths, finish reasons, token counts, call counts and grades. Two matching failures still count as failures. Results include all timeouts at the token limit. Two runs per task cannot establish a universal speed or quality guarantee.
- The [published data](results/) contains timing and equality evidence for synthetic requests. The local service name is part of the request hash. A different alias produces a different input hash.

## DeepSeek beyond 100k input tokens

A separate two-host check for the [DeepSeek patch](deepseek.patch). Each request asks for the exact parcel reference of one invoice among 11,200. The first pair ran control first. The second pair ran the patch first. No prompt tokens were cached. The OS page cache was left intact.

| Seed | Input tokens | First token before → after, s | Total before → after, s | Both correct |
|---:|---:|---:|---:|:---:|
| 1199 | 113633 | 63.42 → 63.27 | 63.66 → 63.42 | Yes |
| 4289 | 113633 | 62.46 → 62.14 | 62.62 → 62.30 | Yes |

Both builds returned the same answers and each passed 2 of 2 lookups. Two examples cannot establish a speedup. They are separate from the 56 tasks and the API median. Timings cover complete responses with a loaded model.

Use the same order within each run on both builds. Restart the server between runs.

~~~sh
native/build/draft-probe 8080 deepseek41-q2-pair deepseek 1199 warm warehouse tool
native/build/draft-probe 8080 deepseek41-q2-pair deepseek 4289 warm tool warehouse
~~~

## Reproduce the test

Use the [full patch list](../../PATCHES.md) for the deployed configuration. To reconstruct this earlier experiment, use the [manual control and patch sequence](#manual-builds-for-this-experiment). To inspect the measurements locally, [replay the results](#replay-published-results).

<!-- verified-preparation -->
## Prepare the accelerated engines

Build the [native tools](../../docs/BUILD.md) first. Run this from the repository root on each Linux host. Pick a fresh source directory. Use the same profile on both machines.

~~~bash
set -eu
profile=deepseek41-q2-pair
export SRC_DIR="$PWD/work/$profile"
export BUILD_DIR="$PWD/build/$profile"
native/build/prepare --profile "$profile" --out "$SRC_DIR"
if [ "$profile" = glm-pair ]; then
    bash tools/build.sh gufo
    bash tools/build.sh laguna
else
    bash tools/build.sh gufo-rx4
fi
~~~

Set `profile` to an ID from the table. The right column links to the C++ changes on top of the engine and its prerequisite patches.

| Model | Profile | Patch order |
| :-- | :-- | :-- |
| DeepSeek V4.1 Flash | `deepseek41-q2-pair` | [deepseek.patch](deepseek.patch) → [span.patch](../block-schedule/span.patch) → [relay.patch](../paired-load/relay.patch) → [field-transfer/deepseek.patch](../field-transfer/deepseek.patch) → [repeated-edits/deepseek.patch](../repeated-edits/deepseek.patch) → [edit-cursor/deepseek.patch](../edit-cursor/deepseek.patch) |
| GLM-5.3 Flash | `glm-pair` | [glm.patch](glm.patch) → [interval.patch](../prompt-partition/interval.patch) → [stripes.patch](../striped-load/stripes.patch) → [field-transfer/glm.patch](../field-transfer/glm.patch) → [edit-cursor/glm.patch](../edit-cursor/glm.patch) |
| Muse Glimmer 1.5 30B | `glimmer-pair` | [muse.patch](muse.patch) → [edit-cursor/muse.patch](../edit-cursor/muse.patch) |
| Qwen3.8 27B | `qwen-27b-pair` | [dense.patch](dense.patch) → [edit-cursor/dense.patch](../edit-cursor/dense.patch) |
| Qwen3.8 Flash Next Q2 | `qwen-fast-pair` | [qwen.patch](qwen.patch) → [rows.patch](../paired-rows/rows.patch) → [flash-q2.patch](../edit-cursor/flash-q2.patch) |
| Qwen3.8 Flash Next Q4 | `qwen-quality-pair` | [flash-q4.patch](flash-q4.patch) → [expert-rows.patch](../fast-start/expert-rows.patch) → [paired-rows/flash-q4.patch](../paired-rows/flash-q4.patch) → [edit-cursor/flash-q4.patch](../edit-cursor/flash-q4.patch) |
| Qwen4 35B A3B | `qwen4-gufo-pair` | [qwen.patch](qwen.patch) → [expert-rows.patch](../fast-start/expert-rows.patch) → [sampled-rows/qwen.patch](../sampled-rows/qwen.patch) → [a3b.patch](../paired-rows/a3b.patch) → [edit-cursor/a3b.patch](../edit-cursor/a3b.patch) |
| Qwen4 35B Uncensored | `qwen4-uncensored-pair` | [qwen.patch](qwen.patch) → [expert-rows.patch](../fast-start/expert-rows.patch) → [uncensored.patch](../paired-rows/uncensored.patch) |

The [C++ command](../../native/cli/prepare.cpp) fetches pinned source revisions, applies dependencies in order and checks the [file hashes](profiles.json). It writes the requested directory only after every check passes. The steps in the manual recipes below are already included. Reapplying them would duplicate patches.

For an offline check of the local patches, run `native/build/prepare --profile glm-pair --check`. The output hashes are checked during preparation. Download weights and launch the selected model separately using its model page and the new build directory. Use the manual instructions below to build a control.
<!-- /verified-preparation -->

## Manual builds for this experiment

Use fresh directories. The accelerated profile above includes these changes already.

### Build a control

Use the same profile on both hosts. Choose two new directories. A keeps the prerequisites that were in use before the first experiment. B includes all patches in the standard profile. Both builds omit the [optional settings for conversation history](../../PATCHES.md#conversation-history).

~~~bash
set -eu
profile=deepseek41-q2-pair
prepare=native/build/prepare
"$prepare" --profile "$profile" --before verified-drafts --out "work/$profile-A"
"$prepare" --profile "$profile" --out "work/$profile-B"
~~~

To isolate one change, pass the experiment directory name. For example, use `--before edit-cursor` for A and `--through edit-cursor` for B with DeepSeek. Both use the same earlier patches. B adds the selected patch and its headers. Both exclude later changes. Omit both flags to prepare the current version.

The name must match exactly one patch in the profile. The tool verifies the full set of output files in a temporary directory, undoes later steps and checks the affected files against their state at the selected point. Replace `--out DIR` with `--check` for an offline check of the selection and input files. Use separate `SRC_DIR` and `BUILD_DIR` values for each build.

<!-- qwen-build -->
### Qwen

Start with the paired profile linked below. Prepare a second source tree, repeat its read-ahead steps and apply the indicated patch immediately before the build. Use the same binaries on both hosts. Keep the two build directories separate.

| Profile | Patch | First set | Reverse set |
| :-- | :-- | --: | --: |
| [Qwen4 35B A3B](../../models/qwen4-35b-a3b/) | [qwen.patch](qwen.patch) | 2083 | 4783 |
| [Qwen4 35B Uncensored](../../models/qwen4-35b-a3b-uncensored/) | [qwen.patch](qwen.patch) | 2083 | 4783 |
| [Qwen3.8 Flash Next Q4](../../models/qwen38-flash-next-q4/) | [flash-q4.patch](flash-q4.patch) | 743 | 2197 |
| [Qwen3.8 Flash Next Q2](../../models/qwen38-flash-next-q2/) | [qwen.patch](qwen.patch) | 2083 | 4783 |

Set `PATCH` to the file in the table. These commands start from the repository root with `SRC_DIR` exported by the selected profile.

~~~bash
set -eu
suite="$PWD/experiments/verified-drafts"
g="$SRC_DIR/gufo-rx4"
git -C "$g" apply --whitespace=error --check "$suite/$PATCH"
git -C "$g" apply --whitespace=error "$suite/$PATCH"
for test in sequences fields maps; do
    c++ -std=c++20 -Wall -Wextra -Werror -O2 -I"$g/src/families/qwen/qwen4exp_engine" \
        "$suite/check_$test.cpp" -o "$SRC_DIR/check_$test"
    "$SRC_DIR/check_$test"
done
bash tools/build.sh gufo-rx4
~~~

Launch with the same profile on both hosts. In the client example below, substitute the served model name, `qwen` for the family and the two set numbers in this table.
<!-- /qwen-build -->

### Qwen3.8 27B

<!-- build-dense -->
[Qwen3.8 27B](../../models/qwen38-27b/) · [dense.patch](dense.patch)

Run from the repository root with the native tools built. The commands apply this patch after the sliced loader. Continue the profile build with both nodes on the same revision.

~~~bash
set -eu
export SRC_DIR="$PWD/work/verified-dense"
export BUILD_DIR="$PWD/build/verified-dense"
suite="$PWD/experiments/verified-drafts"
g="$SRC_DIR/gufo-rx4"
native/build/prepare --out "$SRC_DIR" gufo-rx4 muse
bash experiments/read-ahead/apply.sh "$g" sliced
git -C "$g" apply --whitespace=error --check "$suite/dense.patch"
git -C "$g" apply --whitespace=error "$suite/dense.patch"
for test in fields maps; do
    c++ -std=c++20 -Wall -Wextra -Werror -O2 -pthread -I"$g/src/models/qwen/hip/dflash" \
        "$suite/check_$test.cpp" -o "$SRC_DIR/check_$test"
    "$SRC_DIR/check_$test"
done
bash tools/build.sh gufo-rx4
~~~

For the control, use two other fresh directories, with the same preparation and build lines. Skip the patch and its tests. For both builds select the same settings on the model page and pass the corresponding directory in `--build`.

For the runs below use the served model name, family `qwen` and sets 2083 then 4783.

### DeepSeek V4.1 Flash

<!-- build-deepseek -->
[DeepSeek V4.1 Flash](../../models/deepseek-v41-flash/) · [deepseek.patch](deepseek.patch)

Run from the repository root with the native tools built. The commands apply this patch after the combined overlap patch. Continue the profile build with both nodes on the same revision.

~~~bash
set -eu
export SRC_DIR="$PWD/work/verified-deepseek"
export BUILD_DIR="$PWD/build/verified-deepseek"
suite="$PWD/experiments/verified-drafts"
g="$SRC_DIR/gufo-rx4"
native/build/prepare --out "$SRC_DIR" gufo-rx4 muse
bash experiments/deepseek-overlap/combined/apply.sh "$g"
git -C "$g" apply --whitespace=error --check "$suite/deepseek.patch"
git -C "$g" apply --whitespace=error "$suite/deepseek.patch"
for test in sequences fields maps; do
    c++ -std=c++20 -Wall -Wextra -Werror -O2 -pthread -I"$g/src/models/deepseek41flash/runtime" \
        "$suite/check_$test.cpp" -o "$SRC_DIR/check_$test"
    "$SRC_DIR/check_$test"
done
bash tools/build.sh gufo-rx4
~~~

For the control, use two other fresh directories, with the same preparation and build lines. Skip the patch and its tests. For both builds select the same settings on the model page and pass the corresponding directory in `--build`.

For the runs below use the served model name, family `deepseek` and sets 2083 then 4783.

### GLM-5.3 Flash

<!-- build-glm -->
[GLM-5.3 Flash](../../models/glm53-flash/) · [glm.patch](glm.patch)

Run from the repository root with the native tools built. The commands apply this patch after the Laguna read-ahead patch (includes Q6_K kernels). Continue the profile build with both nodes on the same revision.

~~~bash
set -eu
export SRC_DIR="$PWD/work/verified-glm"
export BUILD_DIR="$PWD/build/verified-glm"
suite="$PWD/experiments/verified-drafts"
g="$SRC_DIR/laguna"
native/build/prepare --out "$SRC_DIR" gufo muse laguna
bash experiments/read-ahead/apply.sh "$g" laguna
git -C "$g" apply --whitespace=error --check "$suite/glm.patch"
git -C "$g" apply --whitespace=error "$suite/glm.patch"
for test in sequences fields maps; do
    c++ -std=c++20 -Wall -Wextra -Werror -O2 -pthread -I"$g/src/models/glm53_flash" \
        "$suite/check_$test.cpp" -o "$SRC_DIR/check_$test"
    "$SRC_DIR/check_$test"
done
bash tools/build.sh gufo
bash tools/build.sh laguna
~~~

For the control, use two other fresh directories, with the same preparation and build lines. Skip the patch and its tests. For both builds select the same settings on the model page and pass the corresponding directory in `--build`.

For the runs below use the served model name, family `glm` and sets 2083 then 4783.

### Muse Glimmer


Build the [native tools](../../docs/BUILD.md) and follow [the Muse profile](../../models/muse-glimmer-15-30b/#matched-engine-tests) for the control. Use distinct working directories. For the trial apply the patch after preparing the same sources. Set the transport, weights, `ROLE` (`rank0` or `rank1`), `ROOT` and `RAIL` following [the launch guide](../../docs/RUN.md). Start both ranks in the documented order.

~~~bash
# From the repository root, on each host
export SRC_DIR="$PWD/work/verified-muse"
export BUILD_DIR="$PWD/build/verified-muse"
native/build/prepare --out "$SRC_DIR" gufo-rx4 muse
bash experiments/read-ahead/apply.sh "$SRC_DIR/gufo-rx4" gufo
patch="$PWD/experiments/verified-drafts/muse.patch"
git -C "$SRC_DIR/muse" apply --check "$patch"
git -C "$SRC_DIR/muse" apply "$patch"
c++ -std=c++20 -Wall -Wextra -Werror -I"$SRC_DIR/muse" \
    experiments/verified-drafts/check_muse.cpp -o "$SRC_DIR/check_muse"
"$SRC_DIR/check_muse"
bash tools/build.sh gufo-rx4
native/build/launch muse-glimmer-15-30b "$ROLE" --root "$ROOT" --rail "$RAIL" \
    --build "$BUILD_DIR" --read-ahead stride-draft --run
~~~

Run the loopback client on the coordinator once per fresh launch. Save each run in a separate directory. Change the model alias and port to the values served there.

~~~bash
suite=experiments/verified-drafts
native/build/draft-probe 8080 muse-glimmer-15-30b muse 743 $(cat "$suite/study.txt") > forward.jsonl
# Use a fresh process for the other build and each order
native/build/draft-probe 8080 muse-glimmer-15-30b muse 915 $(cat "$suite/mirror.txt") > reverse.jsonl
~~~

For an offline check, run `ctest --test-dir native/build --output-on-failure`, then `native/build/pages --check`. The latter regenerates the comparisons and SVG charts in memory and rejects a stale number or image.

## Compare two builds

Use the same weights and settings. A is the baseline and B is the build under test. The example uses Muse. Substitute your serving alias, family and port. Restart the corresponding engine on both hosts before **each** `draft-probe` command. The experimenter controls run order. The logs alone cannot establish binary identity or launch order.

~~~bash
suite=experiments/verified-drafts
model=muse-glimmer-15-30b
family=muse
native/build/draft-probe 8080 "$model" "$family" 743 $(cat "$suite/study.txt") > a1.jsonl
native/build/draft-probe 8080 "$model" "$family" 743 $(cat "$suite/study.txt") > b1.jsonl
native/build/draft-probe 8080 "$model" "$family" 915 $(cat "$suite/mirror.txt") > b2.jsonl
native/build/draft-probe 8080 "$model" "$family" 915 $(cat "$suite/mirror.txt") > a2.jsonl
native/build/compare-runs "$model" 743 915 a1.jsonl b1.jsonl b2.jsonl a2.jsonl --svg pair.svg
~~~

The [C++ comparison tool](../../native/cli/compare-runs.cpp) checks the request list, order and hashes. It excludes one warm-up per run. Its JSON covers 28 tasks in both orders, including wrong answers. The match count checks response and reasoning hashes, finish reason, token and tool call counts, and the grade. Correctness is listed separately.

Decode speed divides total generated tokens by total generation time. Request time includes prompt processing. A positive change means faster decode or longer elapsed time, depending on the row. The 95% interval uses 10,000 bootstrap samples of tasks with replacement. Each task keeps its two orders together. This interval does not measure variance across days or hardware.

If responses or cached token counts differ, the tool lists the differences in JSON, exits with code 3 and skips the chart. Invalid input returns code 2. Add `--phone` for a narrow layout or `--ru` for Russian. Choose a new file path for the SVG. [Checks](compare.hpp) · [Rendering](compare_svg.hpp)

## Replay published results

Build the [native tools](../../docs/BUILD.md) and run these commands from the repository root. They use the saved measurements and need no weights, server or GPU. The program rebuilds the request hashes, checks output and cache agreement and recomputes the totals. A replay checks the analysis. It cannot establish the speed of another computer.

~~~bash
cmp=native/build/compare-runs
d=experiments/block-schedule
g=experiments/prompt-partition
"$cmp" --archive "$d/results/deepseek.json" --svg deepseek.svg
"$cmp" --archive "$g/results/glm.json" --svg glm53.svg
"$cmp" --archive "$d/sampling/deepseek.json" --svg deepseek-sampling.svg
"$cmp" --archive "$g/sampling/glm.json" --svg glm53-sampling.svg
~~~

Use the same commands with any of the eight [original comparisons](results/). The 56-pair files cover 28 tasks in both orders. The 52-pair files cover 16 tasks with several sampling settings. The `source` field identifies archive reports. The SVG writer refuses to overwrite an existing file.

### Compare sampling settings

Collect the four standard output logs from [paired-probe](../../native/cli/paired-probe.cpp) in AB then BA order. Use the same initial random state within each pair as described for [DeepSeek](../block-schedule/README.md) or [GLM 5.3](../prompt-partition/README.md). Use [sdk.txt](../block-schedule/sdk.txt) and set 2933 for A1 and B1. Use [sdkback.txt](../block-schedule/sdkback.txt) and set 4729 for B2 and A2. Keep the two test-only random initialization patches out of the serving build.

~~~bash
native/build/compare-runs glm-pair 2933 4729 a1.jsonl b1.jsonl b2.jsonl a2.jsonl \
    --sampling --svg local-sampling.svg
~~~

The JSON groups the 52 non-warm-up observations by mode. Read `modes.D` for the 32 default SDK cases with thinking disabled and no temperature override. L and H use low and high reasoning. T and R keep the task template, R also sets a request seed. The aggregate interval uses 10,000 resamples of the 16 tasks. All settings and both orders for one task stay together. This series tests token selection under matched initial conditions. A new random stream can yield a different answer.
