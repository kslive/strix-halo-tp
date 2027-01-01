# Reading weights during GPU transfers

**[Русский](README.ru.md) · [Home](../../README.md) · [Experiments](../../LAB.md) · [Results](../../RESULTS.md) · [C++ & HIP](../../PATCHES.md)**

<details>
<summary>On this page</summary>

- [Two hosts before and after tuning](#two-hosts-before-and-after-tuning)
- [Time saved on Qwen4](#time-saved-on-qwen4)
- [What changed](#what-changed)
- [Sizing each read on Uncensored](#sizing-each-read-on-uncensored)
- [Separating the effects on A3B](#separating-the-effects-on-a3b)
- [Repeated Qwen4 requests](#repeated-qwen4-requests)
- [First requests after a reload](#first-requests-after-a-reload)
- [Longer Qwen4 answers](#longer-qwen4-answers)
- [Transfer to other prompts](#transfer-to-other-prompts)
- [Run it](#run-it)

</details>

[Models](../../RESULTS.md#one-stream-on-two-machines) · [Reproduce](METHOD.md) · [Profiles](profiles.json) · [Timings](runs.json) · [Summary](summary.json)

The largest gain in the short Qwen4 test came from adjusting the read limit to the size of the exchange. [Uncensored](#sizing-each-read-on-uncensored) finished faster on 19 of 20 short answers. On [twelve different prompts](#transfer-to-other-prompts) in both orders after fresh loads, it finished faster in 21 of 24 comparisons. All 44 output pairs matched.

The isolated engine tests use pooled decode rates on two Radeon 8060S GPUs. The [main table](../../RESULTS.md#one-stream-on-two-machines) uses serving API medians. We check separate prompts, output matches and graded tasks before promoting a new profile.

## Two hosts before and after tuning

<picture>
  <source media="(max-width: 600px)" srcset="../../assets/read-ahead-small-va51093cc85df.svg">
  <img alt="Pooled decode rates on two hosts before and after changing read-ahead." src="../../assets/read-ahead-vea65440fc5cd.svg">
</picture>

<!-- short-runs -->
| Model | Profile | Before, tok/s | After, tok/s | Change | Faster | Matched |
| :-- | :-- | --: | --: | --: | --: | --: |
| Qwen4 35B Uncensored | `size3` | 125.19 | 134.72 | +7.62% | 19/20 | 20/20 |
| Qwen4 35B A3B | `line8` | 127.88 | 132.05 | +3.26% | 17/20 | 20/20 |
| Qwen3.8 Flash Next Q4 | `width-fixed` | 78.44 | 80.69 | +2.87% | 20/20 | 20/20 |
| Qwen3.8 Flash Next Q2 | `line6` | 93.43 | 95.05 | +1.73% | 19/20 | 20/20 |
| Qwen3.8 27B | `both-full` | 34.68 | 35.21 | +1.53% | 19/20 | 20/20 |
| Muse Glimmer 1.5 30B | `stride-draft` | 42.44 | 42.93 | +1.15% | 16/20 | 20/20 |
| GLM-5.3 Flash | `read8` | 35.16 | 35.47 | +0.88% | 20/20 | 20/20 |
<!-- /short-runs -->

<!-- engine-notes -->
**Qwen4 35B Uncensored** gained **+7.62%** on short answers and **Qwen4 A3B** gained **+3.26%**. On [twelve other prompts](#transfer-to-other-prompts) after a fresh load and warm-up, the gains were **+1.89%** and **+1.15%** respectively. When the forward pass followed a longer workload, A3B scored **−0.42%**.

<details>
<summary>What each engine change contributed</summary>

**Qwen4 Uncensored** · With the build and stride held fixed, the switch from a fixed to an [adaptive read limit](#sizing-each-read-on-uncensored) gave **+2.82%**.

**Flash Next Q2** gained **+1.73%** with a 6 MiB limit. [Changing just the stride](payload/#change-the-stride) in the same build gave **+0.70%**.

**Flash Next Q4** gained **+2.87%** over its original profile and **+2.37%** in a [second test](price/#combining-both-changes-on-flash-next-q4). With the same weight reads, [choosing the draft length](price/#both-orders-on-flash-next-q4) added **+0.94%**. It slowed down Q2 and both Qwen4 models.

**Qwen3.8 27B** · `both-full` · **+1.53%**. In the same build, [changing just the GPU workgroups](sliced/#both-orders) gave **+0.33%**.

**GLM-5.3 Flash** · `read8` · **+0.88%**. [Changing the read limits](laguna/) in the same build gave **+0.41%**.

**Muse Glimmer 1.5 30B** · `stride-draft` · **+1.15%**. [INT4 reads and draft cost](gufo/#muse-glimmer-15-30b)

</details>

[All runs](runs.json) · 376 runs, 4996 responses · [Patches and commands](METHOD.md) · [Data](summary.json)
<!-- /engine-notes -->

Both hosts generated one answer together. The same ten prompts ran in both orders. The `line6` and `line8` profiles read one 32-bit word per 64 bytes with limits of 6 and 8 MiB respectively. The `size3` profile varies the limit with the transfer size. We tuned on these ten prompts, then checked separate prompts below.

## Time saved on Qwen4

Each profile produced 116 answers after tuning. We counted 20 long answers, 36 responses to other prompts and 60 repeated short requests, counting each capture once. Time runs from each request to its last token, including the wait for the first token. Decode rates use the intervals between tokens. Savings depend on this mix of requests.

<!-- combined-runs -->
| Profile | Before, tok/s | After, tok/s | Change | Time, s | Saved, s |
| :-- | --: | --: | --: | --: | --: |
| A3B · `line8` | 138.21 | 139.41 | +0.87% | 624.41 → 619.17 | 5.23 |
| Uncensored · `size3` | 136.52 | 138.67 | +1.58% | 630.31 → 620.89 | 9.42 |
<!-- /combined-runs -->

## What changed

During a transfer each GPU already knows some of the weights it will need next. A small set of workgroups touches those weights while the peer finishes its part of the current layer. The next matrix operation still reads every required weight. A short stride can waste bandwidth on the same cache lines. A large read region can evict data that the current layer still needs.

The [DeepSeek experiment](../deepseek-overlap/) motivated this test. Each model has its own layout, transfer pattern and starting configuration. Some profiles already read ahead.

| Engine path | What the test changes |
| :-- | :-- |
| [Gufo · Qwen and Muse](gufo/) | Distance between reads, number of workgroups, limits for feed-forward weights and the following layer |
| [Gufo · variable size](payload/) | Read limit derived from the size of the activation exchange |
| [Qwen3.8 27B](dense/) | Peer addition and weight reads in the same HIP launch |
| [27B · half-width matrices](sliced/) | Q5_K and IQ4_XS workgroup selection by local shape and token count |
| [Qwen · DFlash width](price/) | Number of draft tokens to verify based on 5,460 two-GPU cycles |
| [Laguna · GLM](laguna/) | Separate limits for KDA projections and expert routing |

On **Flash Next Q4**, `width-fixed` gained 2.87% over the original profile. To [isolate draft length](price/#both-orders-on-flash-next-q4), we fixed the read settings and changed only the width rule. Across both orders it gained 0.94%, won 16 of 20 comparisons and matched all 20 outputs. In the first pass, all three rules slowed down Q2 and both Qwen4 models.

In a [second test](price/#combining-both-changes-on-flash-next-q4), the full Q4 profile gained 2.37% over the original preset. Adding an adaptive read limit to it saved less than 0.03% and won 10 of 20 responses.

## Sizing each read on Uncensored

The `size3` profile budgets 3 MiB plus 64 bytes per byte of partial results in flight. It stops at 8 MiB or the end of the tensor, whichever comes first. [C++ calculation](payload/strix_payload.hpp)

<!-- read-limits -->
| Control | Before, tok/s | With `size3`, tok/s | Gain | Wins |
| :-- | --: | --: | --: | --: |
| `base` · original preset | 125.19 | 134.72 | +7.62% | 19/20 |
| `built` · new build, original settings | 128.51 | 134.72 | +4.83% | 19/20 |
| `line8` · same build, fixed 8 MiB | 131.03 | 134.72 | +2.82% | 17/20 |
<!-- /read-limits -->

The last row isolates the adaptive limit. All 20 outputs matched in each comparison. Each row has its own baseline.

## Separating the effects on A3B

Each row ends at `line8`. The control changes, so the percentages cannot be added.

<!-- stride-controls -->
| Control | Before, tok/s | With `line8`, tok/s | Gain | Wins |
| :-- | --: | --: | --: | --: |
| `base` · original preset | 127.88 | 132.05 | +3.26% | 17/20 |
| `read8` · original build, 8 MiB | 128.68 | 132.05 | +2.62% | 16/20 |
| `built8` · same build, 8 MiB, original stride | 129.13 | 132.05 | +2.27% | 14/20 |
<!-- /stride-controls -->

The stride comparison holds the executable and read limit fixed. The original build with 8 MiB alone gained 0.62% over `base`. Removing one distinct prompt at a time leaves the full change between +3.01% and +3.62%. The ten prompts occur twice each.

## Repeated Qwen4 requests

The same ten short prompts ran back to back in both orders. The first test reused prompts from the preceding long answers. The next two tests followed twelve other prompts. Both profiles had the same number of full prefix cache hits in each row.

<!-- cached-runs -->
| Model | After | Full hits | Median, tok/s | Pooled, tok/s | Matched |
| :-- | :-- | --: | --: | --: | --: |
| A3B | Long | 20/20 | 124.58 → 121.72 (-2.30%) | 129.08 → 128.73 (-0.27%) | 20/20 |
| A3B | 12 prompts, reverse | 10/20 | 123.58 → 120.28 (-2.67%) | 129.93 → 129.83 (-0.08%) | 20/20 |
| A3B | 12 prompts, forward | 10/20 | 123.41 → 119.27 (-3.36%) | 127.14 → 127.93 (+0.63%) | 20/20 |
| Uncensored | Long | 20/20 | 123.66 → 126.96 (+2.67%) | 131.00 → 131.52 (+0.40%) | 20/20 |
| Uncensored | 12 prompts, reverse | 10/20 | 123.21 → 125.80 (+2.10%) | 128.50 → 131.98 (+2.70%) | 20/20 |
| Uncensored | 12 prompts, forward | 10/20 | 122.74 → 126.41 (+2.99%) | 128.85 → 133.54 (+3.65%) | 20/20 |
<!-- /cached-runs -->

Both A3B versions made the same arithmetic error and returned the correct tool call. See [response checks](#response-checks) for scores.

## First requests after a reload

We started four sessions in order. The first and last used the original profile. Both middle sessions used the new profile. Each session started with a warm-up and then the API speed workload. This puts each profile first in one comparison and second in the other. We matched the prompts and pooled both sessions per profile. The median gives every request the same weight. The pooled rate divides all generated tokens after the first by total decode time. A slow answer counts for more in the pooled rate.

<!-- reloaded -->
| Model | Profile | Median, tok/s | Pooled, tok/s | Faster | Matched |
| :-- | :-- | --: | --: | --: | --: |
| Qwen4 35B A3B | `line8` | 119.80 → 125.57 (+4.81%) | 126.72 → 130.74 (+3.17%) | 29/40 | 40/40 |
| Qwen4 35B Uncensored | `size3` | 122.85 → 126.54 (+3.00%) | 127.71 → 131.53 (+2.99%) | 34/40 | 40/40 |
| Qwen3.8 Flash Next Q2 | `line6` | 89.22 → 92.83 (+4.05%) | 93.22 → 94.96 (+1.87%) | 36/40 | 40/40 |
| Qwen3.8 Flash Next Q4 | `width-fixed` | 75.67 → 77.11 (+1.90%) | 78.63 → 80.57 (+2.47%) | 40/40 | 40/40 |
| Muse Glimmer 1.5 30B | `stride-draft` | 42.85 → 43.64 (+1.85%) | 42.52 → 43.13 (+1.43%) | 18/20 | 20/20 |
| GLM-5.3 Flash | `read8` | 35.23 → 35.35 (+0.36%) | 35.25 → 35.40 (+0.41%) | 37/40 | 40/40 |
| Qwen3.8 27B | `both-full` | 33.39 → 33.63 (+0.70%) | 34.58 → 34.94 (+1.03%) | 37/40 | 40/40 |
<!-- /reloaded -->

## Longer Qwen4 answers

The same ten prompts in both orders, with a 2,048-token limit. The model may finish early.

<!-- long-runs -->
| Model | Profile | Before, tok/s | After, tok/s | Change | Faster | Matched |
| :-- | :-- | --: | --: | --: | --: | --: |
| Qwen4 35B A3B | `line8` | 147.36 | 150.34 | +2.02% | 14/20 | 20/20 |
| Qwen4 35B Uncensored | `size3` | 146.96 | 149.41 | +1.67% | 14/20 | 20/20 |
<!-- /long-runs -->

## Transfer to other prompts

Each profile ran [twelve separate prompts](../deepseek-projections/holdout.json) in both orders with a 1,024-token limit per answer. We selected the read stride and budget on the short suite.

<picture>
  <source media="(max-width: 600px)" srcset="../../assets/read-held-small-vfc476931083f.svg">
  <img alt="Decode rates on twelve additional prompts in both orders." src="../../assets/read-held-vcd01c40f05b9.svg">
</picture>

Each direction began with a fresh model load followed by warm-up. Decode rates exclude load and warm-up time.

<!-- held-runs -->
| Model | Profile | Before, tok/s | After, tok/s | Change | Faster | Matched |
| :-- | :-- | --: | --: | --: | --: | --: |
| Qwen3.8 Flash Next Q2 | `line6` | 90.26 | 94.73 | +4.95% | 24/24 | 24/24 |
| Qwen3.8 Flash Next Q4 | `width-fixed` | 82.80 | 85.15 | +2.84% | 24/24 | 24/24 |
| Qwen4 35B Uncensored | `size3` | 133.58 | 136.10 | +1.89% | 21/24 | 24/24 |
| Muse Glimmer 1.5 30B | `stride-draft` | 50.19 | 51.11 | +1.84% | 23/24 | 24/24 |
| Qwen3.8 27B | `both-full` | 35.91 | 36.45 | +1.50% | 24/24 | 24/24 |
| Qwen4 35B A3B | `line8` | 136.84 | 138.42 | +1.15% | 17/24 | 24/24 |
| GLM-5.3 Flash | `read8` | 34.51 | 34.68 | +0.47% | 23/24 | 24/24 |
<!-- /held-runs -->

### Effect of earlier requests

The first Qwen4 test ran the forward pass after long and short responses. The comparison above reruns that pass immediately after loading and warming up the model. The tables share the reverse pass, so together they do not represent 48 independent observations.

<!-- mixed-runs -->
| Model | Profile | Before, tok/s | After, tok/s | Change | Faster | Matched |
| :-- | :-- | --: | --: | --: | --: | --: |
| Qwen4 35B Uncensored | `size3` | 132.83 | 134.28 | +1.09% | 16/24 | 24/24 |
| Qwen4 35B A3B | `line8` | 137.66 | 137.09 | -0.42% | 12/24 | 24/24 |
<!-- /mixed-runs -->

### Response checks

Each arrow goes from the original profile to the candidate. A matching verdict means the same pass or fail decision on that task. An output match requires the same visible-text and tool-call digest, token count and stop reason. There are four smoke checks and 24 tasks in each reasoning mode.

<!-- grade-runs -->
| Model | Profile | Smoke / 4 | Direct / 24 | Thinking / 24 | Same verdict | Matched output |
| :-- | :-- | --: | --: | --: | --: | --: |
| Qwen4 35B A3B | `line8` | 3 → 3 | 6 → 6 | 21 → 21 | 52/52 | 52/52 |
| Qwen4 35B Uncensored | `size3` | 3 → 3 | 8 → 8 | 22 → 22 | 52/52 | 52/52 |
| Qwen3.8 Flash Next Q2 | `line6` | 3 → 3 | 11 → 11 | 24 → 24 | 52/52 | 52/52 |
| Qwen3.8 Flash Next Q4 | `width-fixed` | 3 → 3 | 15 → 15 | 23 → 23 | 52/52 | 52/52 |
| Muse Glimmer 1.5 30B | `stride-draft` | 3 → 3 | 11 → 11 | 24 → 24 | 52/52 | 52/52 |
| GLM-5.3 Flash | `read8` | 2 → 2 | 11 → 11 | 21 → 21 | 52/52 | 52/52 |
| Qwen3.8 27B | `both-full` | 3 → 3 | 11 → 11 | 24 → 24 | 52/52 | 52/52 |
<!-- /grade-runs -->

## Run it

Build [Gufo RX4](../../docs/BUILD.md) with the [Gufo](gufo/) and [payload](payload/) changes in that order. The `line8` profile uses a fixed budget. The adaptive limit is disabled. Start both ranks as explained in the [launch guide](METHOD.md) with the same profile and build.

```bash
MODEL=qwen4-35b-a3b
PROFILE=line8
native/build/launch "$MODEL" "$ROLE" --root "$ROOT" --rail "$RAIL" \
    --build "$BUILD_DIR" --read-ahead "$PROFILE" --run
```

[Audit the numbers in C++](../../native/src/ahead_report.cpp) with `native/build/ahead --check`. The [method](METHOD.md) covers prompt sets, warm-ups, first-token latency, digest comparisons and the limits of these measurements.
