# C++ and HIP patches

**[Русский](PATCHES.ru.md) · [Home](README.md) · [Setup](docs/README.md) · [Models](MODELS.md) · [Results](RESULTS.md) · [Experiments](LAB.md) · [Archive](ARCHIVE.md)**

[Patch order](#patch-order-by-model) · [Time by task](#time-by-task) · [History](#conversation-history) · [Decode](#generating-tokens) · [Input](#prompt-processing) · [Loading](#startup) · [Tests](#reproduction)

## Patch order by model

The table compares the engine before the verified draft series with the standard accelerated profile on the same pair of GPUs. It includes **all 56 requests** for each build, including failed checks. Open a timing to inspect the data. [Run order, uncertainty and task breakdown](experiments/engine-pairs/README.md).

<!-- patch-map -->
| Model | Profile | 56 requests, s | Time saved |
| :-- | :-- | --: | --: |
| [Qwen4 35B Uncensored](models/qwen4-35b-a3b-uncensored/) | `qwen4-uncensored-pair` | [92.84 → 88.34](experiments/engine-pairs/results/uncensored.json) | 4.84% |
| [Qwen4 35B A3B](models/qwen4-35b-a3b/) | `qwen4-gufo-pair` | [95.52 → 88.62](experiments/engine-pairs/results/a3b.json) | 7.22% |
| [Qwen3.8 Flash Next Q2](models/qwen38-flash-next-q2/) | `qwen-fast-pair` | [135.55 → 127.19](experiments/engine-pairs/results/flash-q2.json) | 6.17% |
| [Qwen3.8 Flash Next Q4](models/qwen38-flash-next-q4/) | `qwen-quality-pair` | [152.00 → 140.56](experiments/engine-pairs/results/flash-q4.json) | 7.53% |
| [Muse Glimmer 1.5 30B](models/muse-glimmer-15-30b/) | `glimmer-pair` | [359.91 → 205.37](experiments/engine-pairs/results/muse.json) | 42.94% |
| [DeepSeek V4.1 Flash](models/deepseek-v41-flash/) | `deepseek41-q2-pair` | [224.23 → 208.83](experiments/engine-pairs/results/deepseek.json) | 6.87% |
| [GLM-5.3 Flash](models/glm53-flash/) | `glm-pair` | [345.73 → 328.10](experiments/engine-pairs/results/glm.json) | 5.10% |
| [Qwen3.8 27B](models/qwen38-27b/) | `qwen-27b-pair` | [328.59 → 314.80](experiments/engine-pairs/results/dense.json) | 4.20% |

Open a model for the patches applied in the comparison. The profile also prepares dependencies and copies headers.

<details>
<summary>Qwen4 35B Uncensored · qwen4-uncensored-pair</summary>

1. [verified-drafts/qwen.patch](experiments/verified-drafts/qwen.patch)
2. [fast-start/expert-rows.patch](experiments/fast-start/expert-rows.patch)
3. [paired-rows/uncensored.patch](experiments/paired-rows/uncensored.patch)

[All 56 pairs](experiments/engine-pairs/results/uncensored.json) · [Source preparation](experiments/verified-drafts/README.md#prepare-the-accelerated-engines)

</details>

<details>
<summary>Qwen4 35B A3B · qwen4-gufo-pair</summary>

1. [verified-drafts/qwen.patch](experiments/verified-drafts/qwen.patch)
2. [fast-start/expert-rows.patch](experiments/fast-start/expert-rows.patch)
3. [sampled-rows/qwen.patch](experiments/sampled-rows/qwen.patch)
4. [paired-rows/a3b.patch](experiments/paired-rows/a3b.patch)
5. [edit-cursor/a3b.patch](experiments/edit-cursor/a3b.patch)

[All 56 pairs](experiments/engine-pairs/results/a3b.json) · [Source preparation](experiments/verified-drafts/README.md#prepare-the-accelerated-engines)

</details>

<details>
<summary>Qwen3.8 Flash Next Q2 · qwen-fast-pair</summary>

1. [verified-drafts/qwen.patch](experiments/verified-drafts/qwen.patch)
2. [paired-rows/rows.patch](experiments/paired-rows/rows.patch)
3. [edit-cursor/flash-q2.patch](experiments/edit-cursor/flash-q2.patch)

[All 56 pairs](experiments/engine-pairs/results/flash-q2.json) · [Source preparation](experiments/verified-drafts/README.md#prepare-the-accelerated-engines)

</details>

<details>
<summary>Qwen3.8 Flash Next Q4 · qwen-quality-pair</summary>

1. [verified-drafts/flash-q4.patch](experiments/verified-drafts/flash-q4.patch)
2. [fast-start/expert-rows.patch](experiments/fast-start/expert-rows.patch)
3. [paired-rows/flash-q4.patch](experiments/paired-rows/flash-q4.patch)
4. [edit-cursor/flash-q4.patch](experiments/edit-cursor/flash-q4.patch)

[All 56 pairs](experiments/engine-pairs/results/flash-q4.json) · [Source preparation](experiments/verified-drafts/README.md#prepare-the-accelerated-engines)

</details>

<details>
<summary>Muse Glimmer 1.5 30B · glimmer-pair</summary>

1. [verified-drafts/muse.patch](experiments/verified-drafts/muse.patch)
2. [edit-cursor/muse.patch](experiments/edit-cursor/muse.patch)

[All 56 pairs](experiments/engine-pairs/results/muse.json) · [Source preparation](experiments/verified-drafts/README.md#prepare-the-accelerated-engines)

</details>

<details>
<summary>DeepSeek V4.1 Flash · deepseek41-q2-pair</summary>

1. [verified-drafts/deepseek.patch](experiments/verified-drafts/deepseek.patch)
2. [block-schedule/span.patch](experiments/block-schedule/span.patch)
3. [paired-load/relay.patch](experiments/paired-load/relay.patch)
4. [field-transfer/deepseek.patch](experiments/field-transfer/deepseek.patch)
5. [repeated-edits/deepseek.patch](experiments/repeated-edits/deepseek.patch)
6. [edit-cursor/deepseek.patch](experiments/edit-cursor/deepseek.patch)

[All 56 pairs](experiments/engine-pairs/results/deepseek.json) · [Source preparation](experiments/verified-drafts/README.md#prepare-the-accelerated-engines)

</details>

<details>
<summary>GLM-5.3 Flash · glm-pair</summary>

1. [verified-drafts/glm.patch](experiments/verified-drafts/glm.patch)
2. [prompt-partition/interval.patch](experiments/prompt-partition/interval.patch)
3. [striped-load/stripes.patch](experiments/striped-load/stripes.patch)
4. [field-transfer/glm.patch](experiments/field-transfer/glm.patch)
5. [edit-cursor/glm.patch](experiments/edit-cursor/glm.patch)

[All 56 pairs](experiments/engine-pairs/results/glm.json) · [Source preparation](experiments/verified-drafts/README.md#prepare-the-accelerated-engines)

</details>

<details>
<summary>Qwen3.8 27B · qwen-27b-pair</summary>

1. [verified-drafts/dense.patch](experiments/verified-drafts/dense.patch)
2. [edit-cursor/dense.patch](experiments/edit-cursor/dense.patch)

[All 56 pairs](experiments/engine-pairs/results/dense.json) · [Source preparation](experiments/verified-drafts/README.md#prepare-the-accelerated-engines)

</details>
<!-- /patch-map -->

<!-- verified-preparation -->
**[Apply the full patch set by model](experiments/verified-drafts/README.md#prepare-the-accelerated-engines)** · `native/build/prepare --profile glm-pair --out work/glm`
<!-- /verified-preparation -->

Use the [profile manifest](experiments/verified-drafts/profiles.json) for the full file order and hashes. The [base engine patches](MODELS.md#engine-patches) provide tensor parallelism and the transport. Both sides of the comparison already use two GPUs. For earlier single-host measurements see [API results](RESULTS.md).

## Time by task

We summed the elapsed seconds for all eight models, including incorrect replies. Each pair uses the same input on both builds. A negative change means less waiting. The longest requests have the most influence. The [per-model results](experiments/engine-pairs/README.md#which-requests-saved-time) show where this matters most.

<!-- response-cost -->
| Workload | Pairs | Passed per build | Before, s | After, s | Time change |
| :-- | --: | --: | --: | --: | --: |
| Text and code | 128 | 128 | 699.42 | 698.19 | -0.18% |
| Tool calls | 96 | 69 | 341.04 | 179.59 | -47.34% |
| Data and edits | 112 | 92 | 356.67 | 294.13 | -17.53% |
| Long inputs | 32 | 32 | 304.79 | 297.40 | -2.42% |
| Short checks | 80 | 38 | 32.45 | 32.49 | +0.14% |
| **All** | 448 | 359 | 1734.37 | 1501.80 | -13.41% |
<!-- /response-cost -->

## Conversation history

For the two main charts, use the standard profile without `--branch-cache`, `--defer-short-forks` or `--defer-short-turns`. Keep `--read-ahead stride-draft` in both Muse builds. To switch between branches, use the matching settings on **both hosts**. The cache keeps context across requests in a process. Each host has its own limit.

| Model | Prepare (`prepare`) | Run (`launch`) |
| :-- | :-- | :-- |
| DeepSeek V4.1 Flash | No change | `--branch-cache 1` |
| Muse Glimmer 1.5 | [`--defer-short-forks`](experiments/dialogue/early-fork.patch) | `--read-ahead stride-draft --branch-cache 1` |
| Qwen3.8 Flash Next Q2 | [`--defer-short-turns`](experiments/dialogue/keep-on-switch/keep-on-switch.patch) | `--read-ahead line6 --branch-cache 2` |
| Qwen3.8 Flash Next Q4 | [`--defer-short-turns`](experiments/dialogue/keep-on-switch/keep-on-switch.patch) | `--read-ahead width-fixed --branch-cache 2` |

**Isolating the code change.** The DeepSeek comparison changes only the memory limit. For Muse, compare two builds with the same 1 GiB limit. In [that test](experiments/dialogue/README.md#return-to-a-branch-with-1-gib), the Muse patch cut the time for 72 requests by 7.22%. Most of the saving came from two edits near the beginning of a file.

For [Flash Next](experiments/dialogue/README.md#flash-next-with-2-gib), keep 2 GiB per GPU on both builds to isolate the C++ changes. Check the first direct reply, the time to return to a branch and the total separately.

## Generating tokens

A proposal can copy a pattern from context or a recent edit. The target model verifies the proposed tokens and continues from the accepted prefix. Repeating a tool argument can save much more work than writing new text. The matched runs test the complete stack. The links below isolate individual changes.

[Verified drafts](experiments/verified-drafts/README.md) · [Block scheduling](experiments/block-schedule/README.md) · [Field prediction](experiments/field-transfer/README.md) · [Repeated edits](experiments/repeated-edits/README.md) · [Edits near the cursor](experiments/edit-cursor/README.md)

<details>
<summary>Time on passing tasks and tool calls</summary>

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

<a href="experiments/engine-pairs/README.md">
<picture>
  <source media="(max-width: 600px)" srcset="assets/draft-time-small-vbd15a2c099d8.svg">
  <img src="assets/draft-time-v732217bb292e.svg" alt="Time on passing tasks and Muse tool calls, same two hosts." width="100%">
</picture>
</a>

</details>

<details>
<summary>Earlier measurements for individual changes</summary>

<!-- cursor-runs -->
An earlier 56-request comparison isolates [edit prediction from recent tokens](experiments/edit-cursor/README.md). A separate test measures the time spent on 12 edits.
[Qwen4 35B A3B](experiments/edit-cursor/results/a3b.json) · [Qwen3.8 Flash Next Q2](experiments/edit-cursor/results/flash-q2.json) · [Qwen3.8 Flash Next Q4](experiments/edit-cursor/results/flash-q4.json) · [DeepSeek V4.1 Flash](experiments/edit-cursor/results/deepseek.json) · [Muse Glimmer 1.5 30B](experiments/edit-cursor/results/muse.json) · [GLM-5.3 Flash](experiments/edit-cursor/results/glm.json) · [Qwen3.8 27B](experiments/edit-cursor/results/dense.json)
<!-- /cursor-runs -->

<!-- edit-results -->
**DeepSeek V4.1 Flash** · Time for 12 edits **108.14 → 84.61 s** (−21.76%). Time on 63 mixed prompts changed by −1.48%. All 85 outputs matched. Checks passed on 69/85.
<!-- /edit-results -->

<!-- fields-transfer -->
**DeepSeek V4.1 Flash** · Time for 12 transformations in new formats **69.31 → 60.54 s** (−12.66%). Time on 63 mixed prompts changed by −1.41%. All 107 outputs matched. Checks passed on 85/107.

**GLM-5.3 Flash** · Time for 12 transformations in new formats **115.92 → 104.20 s** (−10.11%). Time on 63 mixed prompts changed by −0.02%. All 107 outputs matched. Checks passed on 90/107.
<!-- /fields-transfer -->

<!-- sampling-summary -->
**[Qwen sampling](experiments/sampled-rows/README.md)** · Elapsed time across 52 pairs with matching outputs. A separate set of 196 pairs with default random starts checks quality.

- Qwen4 35B A3B · **79.80 → 71.84 s** (-9.98%) · passed 155 → 156 of 196.
<!-- /sampling-summary -->

<!-- read-ahead -->
**[Before and after tuning on two hosts](experiments/read-ahead/)** · We tested weight read strides, draft length and GPU workgroups. The study separates short and long answers, new prompts and output matches.

[376 runs](experiments/read-ahead/runs.json) · [4996 responses](experiments/read-ahead/summary.json) · [Patches and commands](experiments/read-ahead/METHOD.md)
<!-- /read-ahead -->

</details>

## Prompt processing

[Prompt blocks on GLM 5.3](experiments/prompt-partition/README.md) affect time to first token. [Snapshots in RAM](experiments/dialogue/README.md#return-to-a-branch-with-1-gib) can save work on a branch return. DeepSeek changes the cache limit. Muse also has an [optional C++ patch](experiments/dialogue/early-fork.patch) to avoid a second pass after an early edit. The dialogue report measures that change at equal cache capacity. The 448-pair comparison excludes this mode.

## Startup

Paired loaders distribute reads between the two SSDs. Their timer stops at API readiness. These savings are separate from generation speed.

[Qwen weight reads](experiments/fast-start/README.md) · [Paired Qwen loader](experiments/paired-rows/README.md) · [DeepSeek loader](experiments/paired-load/README.md) · [GLM loader](experiments/striped-load/README.md)

<details>
<summary>Fresh starts by model</summary>

<!-- qrows-ready -->
Mean time until the API was ready **24.99 → 12.10 s** (down 51.6%) across 8 launch pairs. Combined process reads **76.07 → 46.34 GB**. All 93 responses matched, with 69 passing checks. After startup, the 56 main requests took **129.28 → 128.92 s**. Decode rate **154.34 → 154.62 tok/s**.
<!-- /qrows-ready -->

<!-- stripe-ready -->
Mean time until the API was ready **67.46 → 47.05 s** (down 30.3%) across 8 launch pairs. Combined process reads **174.66 → 88.99 GB**. All 93 responses matched, with 72 passing checks. After startup, the 56 main requests took **330.39 → 332.46 s**. Decode rate **46.86 → 46.61 tok/s**.
<!-- /stripe-ready -->

<!-- launch-ready -->
Mean time until the API was ready **61.52 → 43.71 s** (down 29.0%). The faster SSD supplied 35.84 GB to its peer. Faster in 7 of 8 launch pairs. All 93 response pairs matched, with 75 passing checks.
<!-- /launch-ready -->

</details>

## Reproduction

Check the local patch inputs without a GPU. Then regenerate both README charts and check every linked guide against the published data. Run from the repository root after [building the native tools](docs/BUILD.md#build-the-local-tools).

~~~bash
native/build/prepare --profile glm-pair --check
native/build/pages --check
~~~

[Compare two builds](experiments/verified-drafts/README.md#compare-two-builds) · [Replay published data](experiments/verified-drafts/README.md#replay-published-results) · [C++ chart generator](native/src/scoreboard.cpp) · [Raw data](experiments/engine-pairs/results/)
