![Strix Halo TP. Two MS-S1 MAX computers sharing one generation.](assets/strix-halo-vbbb0dd61bfc1.svg)

<div align="center">

**[Русский](README.ru.md) · [Models](MODELS.md) · [Build](docs/BUILD.md) · [Run](docs/RUN.md) · [Experiments](LAB.md)**

</div>

Two **128 GB MS-S1 MAX** systems generate one answer together. The engines split the work between two Radeon 8060S GPUs over direct USB4 links. Each result below measures one stream.

<!-- verified-preparation -->
**[Apply the full patch set by model](experiments/verified-drafts/README.md#prepare-the-accelerated-engines)** · `native/build/prepare --profile glm-pair --out work/glm`
<!-- /verified-preparation -->

<details>
<summary>C++ source and patches by model</summary>

**C++ patches** · [Predicting edits](experiments/edit-cursor/README.md) · [Qwen sampling](experiments/sampled-rows/README.md) · [Repeated edits](experiments/repeated-edits/README.md) · [Field prediction](experiments/field-transfer/README.md) · [Flash Q2 loader](experiments/paired-rows/rows.patch) · [Qwen4 / Flash Q2](experiments/verified-drafts/qwen.patch) · [Flash Q4](experiments/verified-drafts/flash-q4.patch) · [Qwen3.8 27B](experiments/verified-drafts/dense.patch) · [Muse](experiments/verified-drafts/muse.patch) · [DeepSeek TP](experiments/deepseek-overlap/combined/) · [DeepSeek A](experiments/verified-drafts/deepseek.patch) · [DeepSeek B](experiments/block-schedule/span.patch) · [DeepSeek startup](experiments/paired-load/relay.patch) · [Q6_K](experiments/glm-q6/) · [GLM 5.3 A](experiments/verified-drafts/glm.patch) · [GLM 5.3 B](experiments/prompt-partition/interval.patch) · [GLM 5.3 startup](experiments/striped-load/stripes.patch) · [GLM 5.4](engines/llama-glm/engine.patch) · [How to apply](experiments/verified-drafts/#reproduce-the-test)

</details>

## Models

<a href="RESULTS.md">
  <picture>
    <source media="(max-width: 600px)" srcset="assets/throughput-small-v1f4b0b761a58.svg">
    <img alt="Decode speed in tok/s. API medians for eight active profiles and one archived result. The two engine builds each ran 28 tasks twice per active profile." src="assets/throughput-v47c0eb97369b.svg">
  </picture>
</a>

<!-- current-api -->
**[Latest API retest](experiments/verified-drafts/api/) on the installed builds** — Qwen4 35B Uncensored, Qwen4 35B A3B, Qwen3.8 Flash Next Q2, Qwen3.8 Flash Next Q4, Muse Glimmer 1.5 30B, DeepSeek V4.1 Flash, GLM-5.3 Flash, Qwen3.8 27B.
<!-- /current-api -->

<!-- sampling-summary -->
**[Qwen sampling](experiments/sampled-rows/README.md)** · Elapsed time across 52 pairs with matching outputs. A separate set of 196 pairs with default random starts checks quality.

- Qwen4 35B A3B · **79.80 → 71.84 s** (-9.98%) · passed 155 → 156 of 196.
<!-- /sampling-summary -->

The table also includes the archived result for [experimental GLM-5.4](models/glm54-pair/). See the [text repetition and tool-call tests](experiments/decoding-loops/).

**API median** compares one host with two on the same 320-token replies. **Gain** is the change relative to one host.

**[56 requests](experiments/engine-pairs/README.md)** cover 28 tasks in two orders, with 42 distinct inputs. We compared the build before the verified draft experiments with the installed version including all accepted patches in this series. Both ran on the same pair of GPUs. The rate divides total generated tokens by total decode time, including failed checks. Each column has its own scale. A dash means no paired measurement.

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
| [GLM-5.4](models/glm54-pair/) · 32K | — | **10.31** | — | [llama.cpp](engines/llama-glm/engine.patch) | — |
<!-- /models -->

<details>
<summary>Earlier decoder and loader comparisons</summary>

See the separate startup and response measurements for [Flash Q2](experiments/paired-rows/) and [Flash Q4](experiments/fast-start/).

For **DeepSeek**, the [prior 56 pairs](experiments/repeated-edits/results/deepseek.json) compare [field prediction](experiments/field-transfer/results/deepseek.json) with the same build plus [repeated edit prediction](experiments/repeated-edits/). Earlier pairs cover [drafts](experiments/verified-drafts/results/deepseek.json) and [transfer order](experiments/block-schedule/results/deepseek.json). The API column uses a fresh [72-request comparison](experiments/verified-drafts/api/deepseek-v41-flash.json) with [shared reads](experiments/paired-load/), [field prediction](experiments/field-transfer/) and [repeated edit prediction](experiments/repeated-edits/).

A [separate GLM‑5.3 comparison](experiments/field-transfer/results/glm.json) isolated field prediction on the same GPU pair.

<!-- cursor-runs -->
An earlier 56-request comparison isolates [edit prediction from recent tokens](experiments/edit-cursor/README.md). A separate test measures the time spent on 12 edits.
[Qwen4 35B A3B](experiments/edit-cursor/results/a3b.json) · [Qwen3.8 Flash Next Q2](experiments/edit-cursor/results/flash-q2.json) · [Qwen3.8 Flash Next Q4](experiments/edit-cursor/results/flash-q4.json) · [DeepSeek V4.1 Flash](experiments/edit-cursor/results/deepseek.json) · [Muse Glimmer 1.5 30B](experiments/edit-cursor/results/muse.json) · [GLM-5.3 Flash](experiments/edit-cursor/results/glm.json) · [Qwen3.8 27B](experiments/edit-cursor/results/dense.json)
<!-- /cursor-runs -->

</details>

[Repeat the chart test in C++](experiments/verified-drafts/api/#repeat-the-chart-test) · `native/build/bench --model glm-pair --family glm --port 8080 --suite api --out glm-api.jsonl`

[**`compare-runs`** · Compare two builds](experiments/verified-drafts/README.md#compare-two-builds) · [Rebuild an SVG from published data on CPU](experiments/verified-drafts/README.md#replay-published-results)

[Single vs pair](RESULTS.md) · [First C++ API benchmark](experiments/serving/) · [Qwen4 long answers](experiments/gufo-cover/long/) · [397B and MiniMax archive](ARCHIVE.md)

## Qwen sampling on two GPUs

Each pair starts from the same random state and produces the same output. Elapsed time includes prompt processing and failed runs. We check ordinary random initialization separately.

<a href="experiments/sampled-rows/">
<picture>
  <source media="(max-width: 600px)" srcset="assets/sampling-time-small-vd5577e3e8ce7.svg">
  <img alt="Qwen on two GPUs. Time and decode speed across sampling modes." src="assets/sampling-time-v29698650d579.svg" width="100%">
</picture>
</a>

[**C++ patches, modes and input checks**](experiments/sampled-rows/)

## Predicting repeated edits

We compare two builds of each model on identical inputs. When the same substitution recurs in a response, the engine proposes future occurrences. The main model verifies each token. The chart shows total response time, including prompt processing and incorrect answers. We measure open generation separately.

<picture>
  <source media="(max-width: 600px)" srcset="assets/cursor-time-small-v5878a286dfda.svg">
  <img alt="Time on 12 repeated edits before and after the engine change, with a separate comparison on 63 mixed prompts." src="assets/cursor-time-vff35a0799281.svg" width="100%">
</picture>

[Model comparisons, measurements and C++ source](experiments/edit-cursor/README.md)

## Repeated edits with DeepSeek

<!-- edit-results -->
**DeepSeek V4.1 Flash** · Time for 12 edits **108.14 → 84.61 s** (−21.76%). Time on 63 mixed prompts changed by −1.48%. All 85 outputs matched. Checks passed on 69/85.
<!-- /edit-results -->

<picture>
  <source media="(max-width: 600px)" srcset="assets/edit-time-small-v99a335ec31b9.svg">
  <img alt="Time for six edit types. Each row covers two requests on the same scale." src="assets/edit-time-v6c5aebfbdce2.svg" width="100%">
</picture>

[Paired measurements and commands](experiments/repeated-edits/README.md) · [C++](experiments/repeated-edits/rewrite.hpp) · [Patch](experiments/repeated-edits/deepseek.patch)

## Verified field predictions

<!-- fields-transfer -->
**DeepSeek V4.1 Flash** · Time for 12 transformations in new formats **69.31 → 60.54 s** (−12.66%). Time on 63 mixed prompts changed by −1.41%. All 107 outputs matched. Checks passed on 85/107.

**GLM-5.3 Flash** · Time for 12 transformations in new formats **115.92 → 104.20 s** (−10.11%). Time on 63 mixed prompts changed by −0.02%. All 107 outputs matched. Checks passed on 90/107.
<!-- /fields-transfer -->

<picture>
  <source media="(max-width: 600px)" srcset="assets/field-time-small-vd59f73d392a8.svg">
  <img alt="Time to complete each group. Original formats, new formats, control prompts and mixed workloads." src="assets/field-time-va02f7399dedb.svg" width="100%">
</picture>

[Measurements, code and reproduction](experiments/field-transfer/README.md) · [C++](experiments/field-transfer/field_tokens.hpp)

## Verified drafts on two GPUs

<!-- engine-references -->
**[Elapsed time, run order and 95% intervals](experiments/engine-pairs/README.md)**

[Qwen4 35B A3B](experiments/engine-pairs/results/a3b.json) · [Qwen4 35B Uncensored](experiments/engine-pairs/results/uncensored.json) · [Qwen3.8 Flash Next Q2](experiments/engine-pairs/results/flash-q2.json) · [Qwen3.8 Flash Next Q4](experiments/engine-pairs/results/flash-q4.json) · [DeepSeek V4.1 Flash](experiments/engine-pairs/results/deepseek.json) · [Muse Glimmer 1.5 30B](experiments/engine-pairs/results/muse.json) · [GLM-5.3 Flash](experiments/engine-pairs/results/glm.json) · [Qwen3.8 27B](experiments/engine-pairs/results/dense.json)
<!-- /engine-references -->

<!-- draft-summary -->
**Temperature 0** · One active request. Timings exclude loading and warm-up. These gains depend on decoding settings and the kind of request.

**Muse Glimmer** completed 10 successful tool requests in **27.52 s** instead of 137.50 s (5.00×). Over the entire suite, the time for 56 responses fell by **42.9%**. Every output matched the original, including 8 failed checks.

| Model | Passed | Total seconds on passing requests | Time saved | Decode tok/s |
| :-- | --: | --: | --: | --: |
| Muse Glimmer 1.5 30B | 48/56 | 305.26 → 194.56 | **36.3%** | 46.7 → 84.5 |
| Qwen3.8 27B | 42/56 | 288.54 → 275.79 | **4.4%** | 49.2 → 52.6 |
| Qwen3.8 Flash Next Q2 | 42/56 | 116.79 → 109.51 | **6.2%** | 129.6 → 143.5 |
| Qwen3.8 Flash Next Q4 | 47/56 | 146.84 → 135.43 | **7.8%** | 117.8 → 132.4 |
| Qwen4 35B A3B | 45/56 | 86.89 → 80.35 | **7.5%** | 191.6 → 215.6 |
| Qwen4 35B Uncensored | 44/56 | 82.86 → 78.73 | **5.0%** | 196.3 → 212.5 |
| GLM-5.3 Flash | 47/56 | 319.46 → 306.20 | **4.2%** | 44.0 → 45.9 |
| DeepSeek V4.1 Flash | 44/56 | 211.77 → 196.60 | **7.2%** | 56.9 → 61.3 |

Both builds produced identical responses in **448/448** comparisons, including failed checks. Each row uses that model’s own baseline.
<!-- /draft-summary -->

[63 additional checks on long inputs, reasoning and sampling](experiments/verified-drafts/README.md#additional-checks-with-longer-answers-and-inputs)

<a href="experiments/engine-pairs/README.md">
  <picture>
    <source media="(max-width: 600px)" srcset="assets/draft-time-small-vbd15a2c099d8.svg">
    <img alt="Time for tool calls on Muse and mean time per passing request for each model, before and after the C++ patches." src="assets/draft-time-v732217bb292e.svg">
  </picture>
</a>

**[C++ patches, measurements and reproduction](experiments/verified-drafts/)**

**[C++/HIP baseline measurements](experiments/read-ahead/)** · How weight reads and draft length affect speed on two hosts. See long replies and held-out prompts separately.

## GLM-5.4 · Starting both GPUs

[GLM repetition and tool-call checks in C++](experiments/decoding-loops/)

<!-- glm-api-result -->
**GLM-5.4 · LoopAware IQ2**. Both runs used the same weights on the same pair of GPUs. Medians across 20 answers of 320 tokens each were **7.55 → 10.31 tok/s** after the first token and **7.09 → 9.50 tok/s** including the prompt.

**New code** · Median across eight replies after the first token was 7.55 → **12.69 tok/s**.

**One repeated C++ edit** · 7.23 → **57.34 tok/s** after the first token. The model verified 1015 of 1047 output tokens from the input. The full request took 31.06 s. [C++ patch](experiments/verified-edits/sampled.patch) · [All edits](experiments/verified-edits/README.md)

Graded exercises · **76/91 → 75/91**. The new build fixed 1 error and introduced 2. This profile is experimental. [API comparison](experiments/paired-upload/README.md) · [Code, dialogue and history](experiments/decoding-loops/README.md)
<!-- /glm-api-result -->

<!-- glm-starts -->
Median time until the API responds, four fresh starts per setting. **Compact IQ1M** 180.00 → 110.30 s (−38.7%). **LoopAware IQ2** 218.00 → 133.60 s (−38.7%). All 24 paired checks returned the same output. Generation speed is reported separately.
<!-- /glm-starts -->

<a href="experiments/paired-upload/">
<picture>
  <source media="(max-width: 600px)" srcset="assets/glm-start-small-v6bf64f8eabc7.svg">
  <img alt="GLM-5.4 startup time with the original and parallel loaders" src="assets/glm-start-v7b98f4ff84e4.svg" width="100%">
</picture>
</a>

[**Reproduce the comparison**](experiments/paired-upload/) · [C++](experiments/paired-upload/loading.patch) · [JSON](experiments/paired-upload/starts.json)

### Processing a long prompt

<a href="experiments/expert-tiles/">
<picture>
  <source media="(max-width: 600px)" srcset="assets/glm-input-small-ve60fa1900926.svg">
  <img alt="Processing one prompt of 7,375 tokens" src="assets/glm-input-v7cdf615cee0b.svg" width="100%">
</picture>
</a>

[**Repeat the input test**](experiments/expert-tiles/) · [C++](experiments/expert-tiles/route_tiles.hpp) · [JSON](experiments/expert-tiles/prefill.json)

### Testing repeated code edits

These two replies apply the same substitution throughout a module. The API column measures free generation.

<a href="experiments/verified-edits/">
<picture>
  <source media="(max-width: 600px)" srcset="assets/glm-edits-small-ve83df59edd6e.svg">
  <img alt="Verifying edits on GLM-5.4. Two decode rates and total time for six tasks" src="assets/glm-edits-v4f42d8d1f540.svg" width="100%">
</picture>
</a>

[**Repeat the edit tests**](experiments/verified-edits/) · [C++](experiments/verified-edits/sampled.patch) · [JSON](experiments/verified-edits/edits.json)

### Generating structured records

For each new list, the model starts writing the answer. A C++ predictor learns how fields move between records and suggests more rows. GLM checks the suggestions. This chart includes input processing. The API column measures free generation.

<!-- fields-intro -->
On 12 transformations the median decode rate was **15.51 → 52.49 tok/s**. Including input it was **13.95 → 38.75 tok/s**. The predictor passed 12/12 checks.
<!-- /fields-intro -->

<a href="experiments/record-drafts/">
<picture>
  <source media="(max-width: 600px)" srcset="assets/glm-fields-small-v9082e2734b69.svg">
  <img alt="End-to-end throughput for six transformations on GLM-5.4 IQ2" src="assets/glm-fields-v8c40dd2ab019.svg" width="100%">
</picture>
</a>

[**Repeat both runs**](experiments/record-drafts/) · [C++](experiments/record-drafts/fields.patch) · [JSON](experiments/record-drafts/times.json)

## GLM · how the model handles tools

<!-- glm-checks -->
**GLM-5.3 Flash** passed 15/21 in dialogue, 12/12 with prior reasoning, 5/6 on source code. Repetition was flagged in 0 of 39 exercises.
<!-- /glm-checks -->

Each column represents one exercise. Several signals can occur together. The linked report separates repetition in tool calls, text and reasoning.

<a href="experiments/decoding-loops/">
<picture>
  <source media="(max-width: 600px)" srcset="assets/glm-outcomes-small-v7e1decad9d08.svg">
  <img alt="GLM outcomes per exercise. Correct responses, repetition, empty completions at the limit and invalid calls." src="assets/glm-outcomes-v6c19aefd31df.svg" width="100%">
</picture>
</a>

[**Exercises, results and C++ commands**](experiments/decoding-loops/)

## Qwen · sharing SSD reads at startup

<picture>
  <source media="(max-width: 600px)" srcset="assets/qwen-start-small-ved84b3383ea8.svg">
  <img alt="Mean time to a ready API and total disk reads across two stations." src="assets/qwen-start-v9d5dcd9de8e6.svg" width="100%">
</picture>

[C++ patches, launch pairs and instructions](experiments/paired-rows/mixed.md)

<details>
<summary>Flash Q2 · eight launch pairs</summary>

<!-- qrows-ready -->
Mean time until the API was ready **24.99 → 12.10 s** (down 51.6%) across 8 launch pairs. Combined process reads **76.07 → 46.34 GB**. All 93 responses matched, with 69 passing checks. After startup, the 56 main requests took **129.28 → 128.92 s**. Decode rate **154.34 → 154.62 tok/s**.
<!-- /qrows-ready -->

<picture>
  <source media="(max-width: 600px)" srcset="assets/qwen-load-small-v7157fb9ead02.svg">
  <img alt="Qwen3.8 Flash Q2 time to ready in eight paired launches." src="assets/qwen-load-v36ecb841142b.svg" width="100%">
</picture>

[All starts, three fractions and the long-input check](experiments/paired-rows/README.md) · [C++](experiments/paired-rows/rows.patch)

</details>

## GLM-5.3 Flash · reading large tensors once

<!-- stripe-ready -->
Mean time until the API was ready **67.46 → 47.05 s** (down 30.3%) across 8 launch pairs. Combined process reads **174.66 → 88.99 GB**. All 93 responses matched, with 72 passing checks. After startup, the 56 main requests took **330.39 → 332.46 s**. Decode rate **46.86 → 46.61 tok/s**.
<!-- /stripe-ready -->

<picture>
  <source media="(max-width: 600px)" srcset="assets/glm-load-small-v0486b032c64f.svg">
  <img alt="Seconds to a ready GLM-5.3 API in each of eight paired starts. Shorter bars are faster." src="assets/glm-load-ve644bac35b88.svg" width="100%">
</picture>

[Build both versions and check the transfers](experiments/striped-load/README.md) · [C++](experiments/striped-load/stripes.patch) · [JSON](experiments/striped-load/starts.json)

## GLM-5.3 Flash · splitting the last prompt block

Each GPU processes a different set of expert rows on partial blocks. Both builds use the same weights and draft verification. The [previous 56-task results](experiments/verified-drafts/results/glm.json) isolate draft verification. The main chart also includes later patches. The API column uses [72 requests with verified field predictions](experiments/verified-drafts/api/glm53-flash.json). [Loader comparison](experiments/field-transfer/previous/glm53-flash.json). The [separate comparison](experiments/striped-load/previous/glm53-flash.json) isolates prompt partitioning.

The short API test stayed flat at 35.65 → 35.63 tok/s. All 72 responses matched, including the failed checks. The time savings came from processing longer prompts.

<a href="experiments/prompt-partition/">
<picture>
  <source media="(max-width: 600px)" srcset="assets/prompt-time-small-va8b1619430c2.svg">
  <img alt="Prompt processing, time to first stream event and total elapsed time before and after the C++ change." src="assets/prompt-time-vefcdb0ec5c9e.svg">
</picture>
</a>

**[C++ code, timing and answer checks](experiments/prompt-partition/)**

## Reading each GPU’s share of the weights

Both hosts keep the original files. The loader skips the other GPU’s part of large expert matrices.

**Qwen4 35B A3B** · Across four pairs of launches, mean weight loading time fell from 12.3 to 9.7 s. The API was ready in 11.8 s on average, down from 14.4 s. All 60 responses matched, including errors. 48 passed the checks.

**Qwen4 35B Uncensored** · Across four pairs of launches, mean weight loading time fell from 12.4 to 9.7 s. The API was ready in 12.1 s on average, down from 14.4 s. All 60 responses matched, including errors. 48 passed the checks.

Flash Q4 loaded faster in 3 of 4 pairs. The chart includes the slower run.

<a href="experiments/fast-start/">
  <picture>
      <source media="(max-width: 600px)" srcset="assets/load-time-small-v8dffb6fc1c3f.svg">
      <img alt="Mean time to load the model and bytes read by the two engine processes, before and after splitting reads." src="assets/load-time-v3b26a8dbc6d2.svg">
  </picture>
</a>

**[Every start, byte-level audit and build instructions](experiments/fast-start/)**

## Switching conversation branches

The server can continue the current conversation from live memory. RAM snapshots also let it return to an earlier branch. In the Qwen4 test this cut the median wait on a branch change from about 2.8 seconds to 0.12 seconds, at a cost of 14–15 ms on a direct reply. The main chart measures generation speed separately.

<picture>
    <source media="(max-width: 600px)" srcset="assets/dialogue-time-small-vabc70b7d34b3.svg">
    <img alt="Median wait for text across 9 direct replies and 5 changes of branch, with and without extra snapshots." src="assets/dialogue-time-va6d3459926d7.svg">
</picture>

[All turns, corrections, memory and reproduction](experiments/dialogue/)

## Response time

The rates and gains come from the same API calls as the [model table](#models). The timing columns show the median wait for the first and 320th tokens on two hosts.

<a href="RESULTS.md">
  <picture>
    <source media="(max-width: 600px)" srcset="assets/api-latency-small-vfc3a4063216a.svg">
    <img alt="API speed, gain over one host and response times on two hosts for eight active profiles and one archived result." src="assets/api-latency-vc543470e02c9.svg">
  </picture>
</a>

## C++/HIP tuning results

<!-- read-ahead -->
**[Before and after tuning on two hosts](experiments/read-ahead/)** · We tested weight read strides, draft length and GPU workgroups. The study separates short and long answers, new prompts and output matches.

[376 runs](experiments/read-ahead/runs.json) · [4996 responses](experiments/read-ahead/summary.json) · [Patches and commands](experiments/read-ahead/METHOD.md)
<!-- /read-ahead -->

## DeepSeek V4.1 Flash 1214

<a href="models/deepseek-v41-flash/">
  <picture>
    <source media="(max-width: 600px)" srcset="assets/deepseek-1214-small-v9f1e3a6f5275.svg">
    <img alt="DeepSeek at 1M. Code and prose speeds, plus a separate test of the C++ loader." src="assets/deepseek-1214-vff5f80defca0.svg">
  </picture>
</a>

<!-- deepseek -->
[Deployed API](experiments/verified-drafts/api/deepseek-v41-flash.json) · **42.68 tok/s** median across 20 responses, with a 1M window, temperature zero and reasoning off. Median time to the first token was 250 ms.

Pooled throughput reached **61.97** tok/s on code, **39.18** on prose and **45.94** overall. The 50 tok/s threshold was reached by 8 of 8 code replies and 0 of 12 prose replies.
<!-- /deepseek -->

[Patches and measurements](experiments/deepseek-overlap/) · [Chat settings and first token](experiments/deepseek-overlap/SAMPLING.md) · [Long answers](experiments/deepseek-projections/) · [Routers](experiments/stream-languages/#router-pair)

The model [recovered three records in order](models/deepseek-v41-flash/retrieval.json) from 1,045,271 input tokens. It took **15 min 39 s** to start that answer. On a separate set of [eight JavaScript repairs](experiments/repair/), Off and Low each solved **7/8**. Max solved **5/8** at an 8,192-token limit.

[Original 1M baseline](models/deepseek-v41-flash/speed-1m.json) · [C++ loader](experiments/deepseek-load/) · [C++ router](native/router/) · [Reasoning levels](experiments/effort/)

## DeepSeek V4.1 Flash · sharing SSD reads

<!-- launch-ready -->
Mean time until the API was ready **61.52 → 43.71 s** (down 29.0%). The faster SSD supplied 35.84 GB to its peer. Faster in 7 of 8 launch pairs. All 93 response pairs matched, with 75 passing checks.
<!-- /launch-ready -->

<a href="experiments/paired-load/README.md">
<picture>
  <source media="(max-width: 600px)" srcset="assets/expert-load-small-v26ca08020e2e.svg">
  <img alt="Time until DeepSeek was ready with local reads and with partial transfers, both orders." src="assets/expert-load-vd41fc63b0c6e.svg" width="100%">
</picture>
</a>

**[Build both versions and inspect the results](experiments/paired-load/README.md)** · [C++](experiments/paired-load/shared_rows.hpp) · [HIP](experiments/paired-load/relay.patch)

## DeepSeek V4.1 Flash · overlapping transfers

Both GPUs can start exchanging the shared expert’s output while the selected experts are still running. A is the previous C++ profile. B extends the scheduling rule to verified blocks up to 16 rows. Both builds use the same weights and draft model.

<a href="experiments/block-schedule/README.md">
  <picture>
    <source media="(max-width: 600px)" srcset="assets/block-speed-small-vf3cf767ca108.svg">
    <img alt="Decode speed with the new transfer order for DeepSeek on two GPUs, both launch orders and the 95% interval." src="assets/block-speed-v6e0f520be92e.svg">
  </picture>
</a>

[C++ change](experiments/block-schedule/span.patch) · [Compare 56 + 7 responses](experiments/block-schedule/) · [52 sampling checks](experiments/block-schedule/sampling/deepseek.json)

<!-- history-gpu -->
## GLM 5.4 · cache join on the GPU

In the second pass, the patch copies just the local window and restores the original storage. At **8,192 Q8 rows** this operation ran **2.47–4.16×** faster. At 256 rows the original path won. These ratios cover one operation and cannot predict whole-model tok/s.

<a href="experiments/loop-history/README.md">
  <picture>
    <source media="(max-width: 600px)" srcset="assets/loop-history-small-v9aae25b99bd9.svg">
    <img alt="Q8 cache join time ratio per GPU for 256 to 262144 history rows." src="assets/loop-history-ve99b16838c0e.svg">
  </picture>
</a>

[C++ patch](experiments/loop-history/window.patch) · [Benchmark without weights](experiments/loop-history/) · [All 1,728 pairs](experiments/loop-history/samples.json)
<!-- /history-gpu -->

## Reproduce a run

1. [Pick a recipe](MODELS.md) and [prepare the weights](docs/WEIGHTS.md). This repository distributes source changes and timings. You obtain weights separately.
2. [Build on both hosts](docs/BUILD.md) and [connect the ranks](docs/RUN.md). For a named C++/HIP profile, expand **Build and preview this profile** on the model page. It lists the patches in order and the exact launch flags.
3. [Measure the stream](native/#time-the-stream) using the C++ client. Compare results with [the published runs](RESULTS.md).

Verify the published results from the repository root with the [C++20 build dependencies](docs/BUILD.md#linux-prerequisites). The check runs without model weights.

```sh
b=native/build
cmake -S native -B "$b" \
  -G Ninja \
  -DCMAKE_BUILD_TYPE=Release
cmake --build "$b" -j4 \
  --target pages
"$b/pages" --check
```

## Measurement method

The table shows median decode speed across twenty 320-token responses, ten for Muse. [Ten prompts](bench/prompts.json) run at temperature zero with reasoning off. Decode time starts at the first event. A large context window describes capacity. [Near-limit measurements](RESULTS.md#long-context-and-quality) use separate requests.

[Engine changes](MODELS.md#engine-patches) · [Benchmarks](LAB.md) · [Client tools](native/) · [MIT](LICENSE) · [Upstream licenses](LICENSES/)
