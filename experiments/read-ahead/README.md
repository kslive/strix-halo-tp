# Reading weights during GPU transfers

[Русский](README.ru.md) · [Models](../../README.md#models) · [Reproduce](METHOD.md) · [Profiles](profiles.json) · [Timings](runs.json) · [Summary](summary.json)

**Qwen4 35B A3B** generated 320-token responses at **132.055 tok/s** with an 8 MiB read limit and a 64-byte stride. The original two-host profile reached **127.885 tok/s**. Across two prompt orders, the new profile won 17 of 20 comparisons. All 20 response pairs matched.

These are pooled rates from isolated engine runs on two Radeon 8060S GPUs. The [main table](../../README.md#models) shows medians. A faster kernel must also work on long responses, separate prompts and the serving API before it appears there.

## Two hosts before and after tuning

<picture>
  <source media="(max-width: 600px)" srcset="../../assets/read-ahead-small-vdf4ff2cf29c4.svg">
  <img alt="Pooled decode rates on two hosts before and after changing read-ahead." src="../../assets/read-ahead-vca67abdc0c80.svg">
</picture>

<!-- short-runs -->
| Model | Profile | Before, tok/s | After, tok/s | Change | Faster | Matched |
| :-- | :-- | --: | --: | --: | --: | --: |
| Qwen4 35B Uncensored | `size3` | 125.186 | 134.725 | +7.62% | 19/20 | 20/20 |
| Qwen4 35B A3B | `line8` | 127.885 | 132.055 | +3.26% | 17/20 | 20/20 |
| Qwen3.8 Flash Next Q4 | `cover6` | 77.972 | 79.516 | +1.98% | 20/20 | 20/20 |
| Qwen3.8 27B | `wide8` | 34.819 | 35.208 | +1.12% | 19/20 | 20/20 |
| Qwen3.8 Flash Next Q2 | `cover6` | 93.443 | 94.376 | +1.00% | 19/20 | 20/20 |
<!-- /short-runs -->

Both hosts generated one answer together. The same ten prompts ran in both orders. `cover6` and `wide8` use settings in the existing engine. `line8` changes the stride in HIP. `size3` also adjusts the read limit. We tuned on these ten prompts, then checked separate prompts below.

## What changed

During a transfer each GPU already knows some of the weights it will need next. A small set of workgroups touches those weights while the peer finishes its part of the current layer. The next matrix operation still reads every required weight. A short stride can waste bandwidth on the same cache lines. A large read region can evict data that the current layer still needs.

The [DeepSeek experiment](../deepseek-overlap/) motivated this test. Each model has its own layout, transfer pattern and starting configuration. Some profiles already read ahead.

| Engine path | What the test changes |
| :-- | :-- |
| [Gufo · Qwen and Muse](gufo/hint.patch) | Distance between reads, number of workgroups, limits for feed-forward weights and the following layer |
| [Gufo · variable size](payload/payload.patch) | Read limit derived from the size of the activation exchange |
| [Qwen3.8 27B](dense/prime27.patch) | Peer addition and weight reads in the same HIP launch |
| [Laguna · GLM](laguna/kda.patch) | Separate limits for KDA projections and expert routing |

## Sizing each read on Uncensored

The `size3` profile budgets 3 MiB plus 64 bytes per byte of partial results in flight. It stops at 8 MiB or the end of the tensor, whichever comes first. [C++ calculation](payload/strix_payload.hpp)

| Control | Before, tok/s | With `size3`, tok/s | Gain | Wins |
| :-- | --: | --: | --: | --: |
| `base` · original build | 125.186 | 134.725 | +7.62% | 19/20 |
| `built` · new build, original settings | 128.512 | 134.725 | +4.83% | 19/20 |
| `line8` · same build, fixed 8 MiB | 131.033 | 134.725 | +2.82% | 17/20 |

The last row isolates the adaptive limit. All 20 outputs matched in each comparison. Each row has its own baseline.

## Separating the effects on A3B

Each row ends at `line8`. The control changes, so the percentages cannot be added.

| Control | Control tok/s | New tok/s | Change | Wins |
| :-- | --: | --: | --: | --: |
| `base` · original launch | 127.885 | 132.055 | +3.26% | 17/20 |
| `read8` · original build, 8 MiB | 128.679 | 132.055 | +2.62% | 16/20 |
| `built8` · same build, 8 MiB, original stride | 129.128 | 132.055 | +2.27% | 14/20 |

The stride comparison holds the executable and read limit fixed. The original build with 8 MiB alone gained 0.62% over `base`. Removing one distinct prompt at a time leaves the full change between +3.01% and +3.62%. The ten prompts occur twice each.

## A3B beyond the tuning run

| Workload | Before, tok/s | After, tok/s | Change | Faster | Matched |
| :-- | --: | --: | --: | --: | --: |
| Same tasks, up to 2,048 tokens | 147.36 | 150.34 | +2.02% | 14/20 | 20/20 |
| 12 unseen tasks in both orders | 137.66 | 137.09 | −0.42% | 12/24 | 24/24 |
| 320 tokens after long replies, full prefix hits | 129.08 | 128.73 | −0.27% | 12/20 | 20/20 |
| 320 tokens after unseen tasks | 129.93 | 129.83 | −0.08% | 12/20 | 20/20 |

The unseen tasks used natural stops with a 1,024-token limit. The effect depends on the prompt. Serving decisions also need a repeat on the live API. Both versions passed 6 of 24 quality checks with reasoning off and 21 of 24 with reasoning on. Both passed three of four smoke checks. They emitted the correct tool call and made the same arithmetic error.

## Run it

Build [Gufo RX4](../../docs/BUILD.md) with the [Gufo](gufo/) and [payload](payload/) changes in that order. The `line8` profile uses a fixed budget. The adaptive limit is disabled. Start both ranks as explained in the [launch guide](METHOD.md) with the same profile and build.

```bash
MODEL=qwen4-35b-a3b
PROFILE=line8
native/build/launch "$MODEL" "$ROLE" --root "$ROOT" --rail "$RAIL" \
    --build "$BUILD_DIR" --read-ahead "$PROFILE" --run
```

[Audit the numbers in C++](../../native/src/ahead_report.cpp) with `native/build/ahead --check`. The [method](METHOD.md) covers prompt sets, warm-ups, first-token latency, digest comparisons and the limits of these measurements.
