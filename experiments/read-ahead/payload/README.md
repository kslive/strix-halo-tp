# Read limits for Flash Next

**[Home](../../../README.md) · [Experiments](../../../LAB.md) · [Results](../../../RESULTS.md) · [C++ & HIP](../../../PATCHES.md)**

[Fixed and adaptive limits](#fixed-and-adaptive-limits) · [First pass](#first-pass) · [What the adaptive rule adds](#what-the-adaptive-rule-adds) · [Reverse pass](#reverse-pass) · [Reproduce](#reproduce)

[Two-host study](../) · [Patch](payload.patch) · [Limit calculation](strix_payload.hpp) · [Tests](verify.cpp) · [Build guide](../METHOD.md)

Each GPU waits for a partial result from its peer twice in a layer. While data travels over USB4, the GPU can read some weights for the next operation. Too large a read competes with the current operation for bandwidth. Here we use the size of the pending transfer to decide how much to read.

## Fixed and adaptive limits

Let `p` be the size in bytes of **one peer partial**. The formulas give the maximum range from which the kernel samples weights. The kernel reads one 32-bit word every 64 bytes when `STRIX_HINT_STEP=4`. The next matrix operation still reads every weight it needs.

| Profile | Before expert computation | After expert computation |
| :-- | :-- | :-- |
| `line6` | 6 MiB | 6 MiB |
| `line8` | 8 MiB | 8 MiB |
| `size1` | 1 MiB + 96 × p | 1 MiB + 96 × p |
| `size2` | 2 MiB + 128 × p | 2 MiB + 128 × p |
| `size3` | 3 MiB + 64 × p | 3 MiB + 64 × p |
| `size4` | 1 MiB + 64 × p | 2 MiB + 128 × p |

Each adaptive profile stops at 8 MiB or the tensor boundary, whichever comes first. For example, a 16 KiB partial gives `size3` a 4 MiB limit. With an 80 KiB partial it reaches 8 MiB. An empty partial, one over 128 KiB or one whose size is not a multiple of 16 bytes selects the fixed limit. All sizes refer to the read range. Hardware counters are needed to measure actual traffic.

## First pass

<details>
<summary>All eight profiles on Q2 and Q4</summary>

`cover6` uses the original engine with a 6 MiB limit. `built6` repeats that configuration after recompiling with both patches. `line6` changes the stride and `line8` also raises the limit. Each row covers ten prompts with 320 generated tokens each. The rate pools the time between first and last tokens. The final column counts matching output digests, token counts and stop reasons.

<!-- full-runs -->
| Model | Profile | Before, tok/s | After, tok/s | Change | Faster | Matched |
| :-- | :-- | --: | --: | --: | --: | --: |
| Qwen3.8 Flash Next Q2 | `built6` | 93.80 | 94.28 | +0.51% | 9/10 | 10/10 |
| Qwen3.8 Flash Next Q2 | `line6` | 93.80 | 94.88 | +1.15% | 10/10 | 10/10 |
| Qwen3.8 Flash Next Q2 | `line8` | 93.80 | 94.04 | +0.25% | 7/10 | 10/10 |
| Qwen3.8 Flash Next Q2 | `size1` | 93.80 | 94.32 | +0.55% | 9/10 | 10/10 |
| Qwen3.8 Flash Next Q2 | `size2` | 93.80 | 94.51 | +0.76% | 10/10 | 10/10 |
| Qwen3.8 Flash Next Q2 | `size3` | 93.80 | 94.76 | +1.02% | 9/10 | 10/10 |
| Qwen3.8 Flash Next Q2 | `size4` | 93.80 | 94.45 | +0.70% | 10/10 | 10/10 |
| Qwen3.8 Flash Next Q4 | `built6` | 78.82 | 79.16 | +0.43% | 9/10 | 10/10 |
| Qwen3.8 Flash Next Q4 | `line6` | 78.82 | 79.37 | +0.69% | 9/10 | 10/10 |
| Qwen3.8 Flash Next Q4 | `line8` | 78.82 | 79.08 | +0.32% | 6/10 | 10/10 |
| Qwen3.8 Flash Next Q4 | `size1` | 78.82 | 79.29 | +0.60% | 10/10 | 10/10 |
| Qwen3.8 Flash Next Q4 | `size2` | 78.82 | 79.39 | +0.72% | 10/10 | 10/10 |
| Qwen3.8 Flash Next Q4 | `size3` | 78.82 | 79.57 | +0.95% | 10/10 | 10/10 |
| Qwen3.8 Flash Next Q4 | `size4` | 78.82 | 79.13 | +0.40% | 8/10 | 10/10 |
<!-- /full-runs -->

On Q2, `line6` led `size3` by 0.12 tok/s. On Q4, `size3` led `line6` by 0.20 tok/s. We repeated the close comparisons with the prompts in reverse order.

## What the adaptive rule adds

The control here is `line8`. Both sides have the same executable, 64-byte stride and 8 MiB ceiling. Only the limit calculation changes. The rows use the same runs as above. The [main comparison](../) repeats selected profiles in reverse order.

<!-- adaptive -->
| Model | Profile | Before, tok/s | After, tok/s | Change | Faster | Matched |
| :-- | :-- | --: | --: | --: | --: | --: |
| Qwen3.8 Flash Next Q2 | `size1` | 94.04 | 94.32 | +0.30% | 10/10 | 10/10 |
| Qwen3.8 Flash Next Q2 | `size2` | 94.04 | 94.51 | +0.51% | 9/10 | 10/10 |
| Qwen3.8 Flash Next Q2 | `size3` | 94.04 | 94.76 | +0.77% | 10/10 | 10/10 |
| Qwen3.8 Flash Next Q2 | `size4` | 94.04 | 94.45 | +0.44% | 10/10 | 10/10 |
| Qwen3.8 Flash Next Q4 | `size1` | 79.08 | 79.29 | +0.27% | 10/10 | 10/10 |
| Qwen3.8 Flash Next Q4 | `size2` | 79.08 | 79.39 | +0.40% | 10/10 | 10/10 |
| Qwen3.8 Flash Next Q4 | `size3` | 79.08 | 79.57 | +0.62% | 10/10 | 10/10 |
| Qwen3.8 Flash Next Q4 | `size4` | 79.08 | 79.13 | +0.07% | 6/10 | 10/10 |
<!-- /adaptive -->

</details>

## Reverse pass

We reversed the ten prompts and the order of the shortlisted profiles. Each row pools both passes for a total of 20 responses per profile. We bracketed the repeated tests with runs of the original serving preset. Here we compare the settings with `cover6` to isolate the effect of changes after the 6 MiB baseline.

<!-- shortlist -->
| Model | Profile | Before, tok/s | After, tok/s | Change | Faster | Matched |
| :-- | :-- | --: | --: | --: | --: | --: |
| Qwen3.8 Flash Next Q2 | `built6` | 94.31 | 94.39 | +0.09% | 12/20 | 20/20 |
| Qwen3.8 Flash Next Q2 | `line6` | 94.31 | 95.05 | +0.78% | 19/20 | 20/20 |
| Qwen3.8 Flash Next Q2 | `line8` | 94.31 | 94.48 | +0.18% | 13/20 | 20/20 |
| Qwen3.8 Flash Next Q2 | `size3` | 94.31 | 94.93 | +0.66% | 17/20 | 20/20 |
| Qwen3.8 Flash Next Q4 | `built6` | 79.34 | 79.52 | +0.23% | 14/20 | 20/20 |
| Qwen3.8 Flash Next Q4 | `line6` | 79.34 | 79.84 | +0.64% | 19/20 | 20/20 |
| Qwen3.8 Flash Next Q4 | `line8` | 79.34 | 79.43 | +0.12% | 9/20 | 20/20 |
| Qwen3.8 Flash Next Q4 | `size2` | 79.34 | 79.75 | +0.51% | 19/20 | 20/20 |
| Qwen3.8 Flash Next Q4 | `size3` | 79.34 | 79.98 | +0.81% | 20/20 | 20/20 |
<!-- /shortlist -->

### Change the stride

In the same executable, `built6` and `line6` keep the 6 MiB budget. Only the stride changes.

<!-- stride -->
| Model | Profile | Before, tok/s | After, tok/s | Change | Faster | Matched |
| :-- | :-- | --: | --: | --: | --: | --: |
| Qwen3.8 Flash Next Q2 | `line6` | 94.39 | 95.05 | +0.70% | 19/20 | 20/20 |
| Qwen3.8 Flash Next Q4 | `line6` | 79.52 | 79.84 | +0.40% | 18/20 | 20/20 |
<!-- /stride -->

### Change the read limit

We compare each adaptive profile with two fixed limits on the same build. `line6` uses 6 MiB and `line8` holds the upper limit at 8 MiB. All profiles use the same 64-byte stride. These comparisons reuse both passes.

<!-- limits -->
| Model · control | Candidate | Before, tok/s | After, tok/s | Change | Faster | Matched |
| :-- | :-- | --: | --: | --: | --: | --: |
| Q2 · `line6` | `size3` | 95.05 | 94.93 | -0.12% | 8/20 | 20/20 |
| Q2 · `line8` | `size3` | 94.48 | 94.93 | +0.47% | 18/20 | 20/20 |
| Q4 · `line6` | `size2` | 79.84 | 79.75 | -0.12% | 3/20 | 20/20 |
| Q4 · `line6` | `size3` | 79.84 | 79.98 | +0.17% | 8/20 | 20/20 |
| Q4 · `line8` | `size2` | 79.43 | 79.75 | +0.39% | 20/20 | 20/20 |
| Q4 · `line8` | `size3` | 79.43 | 79.98 | +0.69% | 20/20 | 20/20 |
<!-- /limits -->

The fixed 6 MiB setting won on Q2. Changing only the stride improved throughput by 0.70% on Q2 and 0.40% on Q4. On Q4 the adaptive `size3` limit beat `line6` by 0.17% overall, but it won just 8 of 20 responses and 5 of 10 prompts when both orders were pooled per prompt. Omitting one prompt at a time gave a range from −0.02% to +0.24%. With the [modified draft policy](../price/#combining-both-changes-on-flash-next-q4), the adaptive limit added only 0.020 tok/s. We kept the fixed 6 MiB setting.

## Reproduce

Follow the [build guide](../METHOD.md) on both hosts. Apply `gufo` and then `payload` to a fresh Gufo RX4 source tree before compiling. Select the same [profile](../profiles.json) on both ranks. For `size1` through `size4`, check the log for `STRIX_PAYLOAD` followed by the mode, phase (0 before experts and 1 after), partial bytes, limit and size of the actual range. The last field must stay within the limit. Look for both phases on each host.
