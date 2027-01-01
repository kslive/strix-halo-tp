# DFlash verification width on two GPUs

**[Home](../../../README.md) · [Experiments](../../../LAB.md) · [Results](../../../RESULTS.md) · [C++ & HIP](../../../PATCHES.md)**

<details>
<summary>On this page</summary>

- [Timing data](#timing-data)
- [Select a width](#select-a-width)
- [Complete responses](#complete-responses)
- [Both orders on Flash Next Q4](#both-orders-on-flash-next-q4)
- [Combining both changes on Flash Next Q4](#combining-both-changes-on-flash-next-q4)
- [Where the time went](#where-the-time-went)
- [Recompute and build](#recompute-and-build)

</details>

[Study](../) · [Engine change](price.patch) · [Cost model](strix_dflash.hpp) · [Samples](cycles.txt) · [Fitter](fit.cpp)

Each decoding cycle verifies an anchor token and up to seven draft tokens. A longer draft can save another pass through the model. It also makes the current pass slower. This experiment measures that trade-off separately for four two-GPU configurations.

**Only Flash Next Q4 beat its default in the first pass.** Its fastest policy, `width-fixed`, took 39.596 seconds of decode time instead of 40.116. It accepted 27 more draft tokens. On A3B the same policy accepted 16 more tokens and still lost 2.49% in throughput. Extra accepted tokens alone do not predict the result. [Both orders](#both-orders-on-flash-next-q4) put the extra gain from the fixed rule at 0.94%.

## Timing data

We recorded 5,460 cycles on ten 320-token prompts per model. The six integer columns in [cycles.txt](cycles.txt) give the model index, verified rows including the anchor, emitted tokens, and microseconds for preparation, verification and completion. The initial token can be produced outside the measured cycles. The records contain no prompts or answers.

| Index | Model | Cycles | Read profile | Fitted 1 row, ms | Fitted 8 rows, ms |
| --: | :-- | --: | :-- | --: | --: |
| 1 | Qwen4 35B A3B | 1,458 | `line8` | 13.76 | 21.65 |
| 2 | Qwen4 35B Uncensored | 1,450 | `line6` | 13.59 | 21.84 |
| 3 | Flash Next Q2 | 1,236 | `step4` | 21.61 | 37.25 |
| 4 | Flash Next Q4 | 1,316 | `step4` | 23.33 | 43.84 |

The [fitter](fit.cpp) uses the median cycle time at each width. It pulls noisy estimates toward a line fitted across widths, caps the weight of each width at 80 measurements and enforces nondecreasing costs. It also divides total tokens emitted by total measured cycle time. This internal estimate excludes work around the cycles. Report user-visible speed from the [client](../METHOD.md) separately.

## Select a width

We multiply successive draft acceptance probabilities to estimate the chance that the target accepts each full prefix. Their sum estimates extra tokens. Rank zero compares widths, including the option to verify just the anchor. The target still verifies each draft.

| Profile | How it chooses |
| :-- | :-- |
| `width-default` | Use the original width logic in the patched build |
| `width-fixed` | Charge each extra millisecond at the measured average token rate |
| `width-session` | Blend that rate with the current session estimate, correcting for the two-GPU cost of three rows |
| `width-ratio` | Maximize expected tokens per millisecond for this cycle, including the anchor |

The policy applies only to unconstrained greedy requests on the single-sequence path, without log probabilities, up to 8,192 context tokens. Unsupported inputs retain the original width. A width change can affect floating-point evaluation. Check the [response digests and quality decisions](../summary.json) before interpreting a speed gain.

## Complete responses

Each model used the read profile from calibration. The control and all three policies use the same executable. Each row compares ten 320-token responses in the first order with `width-default`. The two systems serve one request at a time. Rates pool generated tokens after the first token and sum the corresponding decode times. The last column counts identical output digests, token counts and stop reasons.

<!-- full-runs -->
| Model | Profile | Before, tok/s | After, tok/s | Change | Faster | Matched |
| :-- | :-- | --: | --: | --: | --: | --: |
| Qwen4 35B A3B | `width-fixed` | 132.04 | 128.75 | -2.49% | 3/10 | 10/10 |
| Qwen4 35B A3B | `width-session` | 132.04 | 129.11 | -2.22% | 2/10 | 10/10 |
| Qwen4 35B A3B | `width-ratio` | 132.04 | 129.57 | -1.87% | 4/10 | 10/10 |
| Qwen4 35B Uncensored | `width-fixed` | 133.38 | 128.73 | -3.49% | 2/10 | 10/10 |
| Qwen4 35B Uncensored | `width-session` | 133.38 | 130.05 | -2.50% | 3/10 | 10/10 |
| Qwen4 35B Uncensored | `width-ratio` | 133.38 | 128.50 | -3.66% | 1/10 | 10/10 |
| Qwen3.8 Flash Next Q2 | `width-fixed` | 94.82 | 92.70 | -2.24% | 2/10 | 10/10 |
| Qwen3.8 Flash Next Q2 | `width-session` | 94.82 | 94.36 | -0.49% | 3/10 | 10/10 |
| Qwen3.8 Flash Next Q2 | `width-ratio` | 94.82 | 93.98 | -0.89% | 2/10 | 10/10 |
| Qwen3.8 Flash Next Q4 | `width-fixed` | 79.52 | 80.56 | +1.31% | 9/10 | 10/10 |
| Qwen3.8 Flash Next Q4 | `width-session` | 79.52 | 80.53 | +1.27% | 8/10 | 10/10 |
| Qwen3.8 Flash Next Q4 | `width-ratio` | 79.52 | 80.43 | +1.14% | 8/10 | 10/10 |
<!-- /full-runs -->

## Both orders on Flash Next Q4

We ran the same prompts in reverse and reversed the order of the four policies. The table pools both runs, including the first pass above. Each comparison uses the same binary and the same weight reads. Only the rule for choosing the draft length changes.

<!-- both-orders -->
| Model | Profile | Before, tok/s | After, tok/s | Change | Faster | Matched |
| :-- | :-- | --: | --: | --: | --: | --: |
| Qwen3.8 Flash Next Q4 | `width-fixed` | 79.94 | 80.69 | +0.94% | 16/20 | 20/20 |
| Qwen3.8 Flash Next Q4 | `width-session` | 79.94 | 80.68 | +0.93% | 17/20 | 20/20 |
| Qwen3.8 Flash Next Q4 | `width-ratio` | 79.94 | 79.97 | +0.04% | 10/20 | 20/20 |
<!-- /both-orders -->

The fixed and session rules finished within 0.01 tok/s of each other. We chose the simpler fixed rule for further checks. Removing each prompt in turn leaves the fixed rule ahead by 0.82–1.08%. The ratio rule's range crosses zero. The [full change](../#two-hosts-before-and-after-tuning) from the original profile also includes weight reads and a new build. The two percentages use different controls.

## Combining both changes on Flash Next Q4

We repeated four settings in one build. Each setting ran ten prompts in the forward order and the same ten in reverse. The second pass also reversed the order of the four settings. Every run used a 64-byte stride. We reloaded the model between settings.

| Read limit | Original draft rule | Fixed cost |
| :-- | :-- | :-- |
| 6 MiB | `width-default` | `width-fixed` |
| [Adaptive, up to 8 MiB](../payload/) | `width-size3` | `width-both` |

The first three rows compare each change with the same control. The last two show what the second change adds. All five comparisons use the same four sets of responses. The earlier width experiment used separate runs.

<!-- factorial -->
| Control | Candidate | Before, tok/s | After, tok/s | Change | Faster | Matched |
| :-- | :-- | --: | --: | --: | --: | --: |
| `width-default` | `width-fixed` | 79.97 | 80.66 | +0.87% | 16/20 | 20/20 |
| `width-default` | `width-size3` | 79.97 | 80.05 | +0.11% | 13/20 | 20/20 |
| `width-default` | `width-both` | 79.97 | 80.68 | +0.90% | 16/20 | 20/20 |
| `width-fixed` | `width-both` | 80.66 | 80.68 | +0.02% | 10/20 | 20/20 |
| `width-size3` | `width-both` | 80.05 | 80.68 | +0.79% | 16/20 | 20/20 |
<!-- /factorial -->

The adaptive limit added 0.020 tok/s to the fixed cost rule. It won 10 of 20 responses and 3 of 10 prompts when both orders were pooled per prompt. Omitting one prompt at a time moved the change between −0.016% and +0.049%. We kept `width-fixed` for the separate prompt test. With the original serving preset as the reference it rose from 78.792 to 80.662 tok/s (+2.37%). The first comparison gave +2.87%.

## Where the time went

Each row covers 3,200 output tokens from the first pass. The `sources` map in [the counter data](drafts.json) links every profile to its exact timing run. The later Q4 comparison uses different captures. A round here counts a verification with at least one draft. Anchor-only steps do not increment that counter. Proposed tokens count drafts sent for verification. The acceptance column divides accepted drafts by proposals. Total decode time uses first-to-last-token intervals from the client. A policy can accept more tokens yet spend longer checking its drafts.

<!-- draft-counts -->
| Model | Width | Rounds with drafts | Proposed | Accepted | Acceptance | Decode time, s |
| :-- | :-- | --: | --: | --: | --: | --: |
| Qwen4 35B A3B | `default` | 1296 | 3324 | 1739 | 52.32% | 24.158 |
| Qwen4 35B A3B | `fixed` | 1298 | 3463 | 1755 | 50.68% | 24.776 |
| Qwen4 35B A3B | `session` | 1368 | 3532 | 1759 | 49.80% | 24.707 |
| Qwen4 35B A3B | `ratio` | 1418 | 3554 | 1755 | 49.38% | 24.619 |
| Qwen4 35B Uncensored | `default` | 1252 | 3220 | 1746 | 54.22% | 23.916 |
| Qwen4 35B Uncensored | `fixed` | 1349 | 3372 | 1764 | 52.31% | 24.780 |
| Qwen4 35B Uncensored | `session` | 1289 | 3288 | 1753 | 53.32% | 24.529 |
| Qwen4 35B Uncensored | `ratio` | 1411 | 3483 | 1763 | 50.62% | 24.825 |
| Qwen3.8 Flash Next Q2 | `default` | 1098 | 3119 | 1963 | 62.94% | 33.641 |
| Qwen3.8 Flash Next Q2 | `fixed` | 1090 | 3222 | 1978 | 61.39% | 34.411 |
| Qwen3.8 Flash Next Q2 | `session` | 1105 | 3245 | 1975 | 60.86% | 33.807 |
| Qwen3.8 Flash Next Q2 | `ratio` | 1155 | 3442 | 1987 | 57.73% | 33.942 |
| Qwen3.8 Flash Next Q4 | `default` | 1095 | 3130 | 1881 | 60.10% | 40.116 |
| Qwen3.8 Flash Next Q4 | `fixed` | 1166 | 3186 | 1908 | 59.89% | 39.596 |
| Qwen3.8 Flash Next Q4 | `session` | 1206 | 3240 | 1917 | 59.17% | 39.614 |
| Qwen3.8 Flash Next Q4 | `ratio` | 1243 | 3355 | 1927 | 57.44% | 39.663 |
<!-- /draft-counts -->

## Recompute and build

```bash
testdir=experiments/read-ahead
c++ -std=c++20 -O2 "$testdir/price/fit.cpp" -o fit
./fit < "$testdir/price/cycles.txt" > table.hpp
cmp table.hpp "$testdir/price/strix_cycle_table.hpp"
bash "$testdir/check.sh"
```

Follow [the build guide](../METHOD.md) with a fresh Gufo RX4 tree. Apply `gufo`, `payload` and `price` in order. Select the profile on both ranks. With a custom policy, rank zero prints `STRIX_DFLASH_COST` followed by the index and mode. Mode 1 is fixed, 2 uses the session and 3 uses the ratio. Calibration and tuning share prompts. Use separate prompts when checking whether gains transfer.
