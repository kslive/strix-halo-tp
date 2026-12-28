# Read limits for Flash Next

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

## First pass on Q2

`cover6` uses the original engine with a 6 MiB limit. `built6` repeats that configuration after recompiling with both patches. `line6` changes the stride and `line8` also raises the limit. Each row covers ten prompts with 320 generated tokens each. The rate pools the time between first and last tokens. The final column counts matching output digests, token counts and stop reasons.

<!-- full-runs -->
| Model | Profile | Before, tok/s | After, tok/s | Change | Faster | Matched |
| :-- | :-- | --: | --: | --: | --: | --: |
| Qwen3.8 Flash Next Q2 | `built6` | 93.799 | 94.275 | +0.51% | 9/10 | 10/10 |
| Qwen3.8 Flash Next Q2 | `line6` | 93.799 | 94.878 | +1.15% | 10/10 | 10/10 |
| Qwen3.8 Flash Next Q2 | `line8` | 93.799 | 94.035 | +0.25% | 7/10 | 10/10 |
| Qwen3.8 Flash Next Q2 | `size1` | 93.799 | 94.318 | +0.55% | 9/10 | 10/10 |
| Qwen3.8 Flash Next Q2 | `size2` | 93.799 | 94.513 | +0.76% | 10/10 | 10/10 |
| Qwen3.8 Flash Next Q2 | `size3` | 93.799 | 94.757 | +1.02% | 9/10 | 10/10 |
| Qwen3.8 Flash Next Q2 | `size4` | 93.799 | 94.452 | +0.70% | 10/10 | 10/10 |
<!-- /full-runs -->

The fixed `line6` profile was fastest in this pass. Its lead over `size3` was about 0.12 tok/s. That small gap calls for a repeat before choosing between the two.

## What the adaptive rule adds

The control here is `line8`. Both sides have the same executable, 64-byte stride and 8 MiB ceiling. Only the limit calculation changes. The rows use the same runs as above. The [main comparison](../) repeats selected profiles in reverse order.

<!-- adaptive -->
| Model | Profile | Before, tok/s | After, tok/s | Change | Faster | Matched |
| :-- | :-- | --: | --: | --: | --: | --: |
| Qwen3.8 Flash Next Q2 | `size1` | 94.035 | 94.318 | +0.30% | 10/10 | 10/10 |
| Qwen3.8 Flash Next Q2 | `size2` | 94.035 | 94.513 | +0.51% | 9/10 | 10/10 |
| Qwen3.8 Flash Next Q2 | `size3` | 94.035 | 94.757 | +0.77% | 10/10 | 10/10 |
| Qwen3.8 Flash Next Q2 | `size4` | 94.035 | 94.452 | +0.44% | 10/10 | 10/10 |
<!-- /adaptive -->

## Reproduce

Follow the [build guide](../METHOD.md) on both hosts. Apply `gufo` and then `payload` to a fresh Gufo RX4 source tree before compiling. Select the same [profile](../profiles.json) on both ranks. For `size1` through `size4`, check the log for `STRIX_PAYLOAD` followed by the mode, phase (0 before experts and 1 after), partial bytes, limit and size of the actual range. The last field must stay within the limit. Look for both phases on each host.
