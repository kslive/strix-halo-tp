# GLM-5.3 Flash on two GPUs

**[Home](../../../README.md) · [Experiments](../../../LAB.md) · [Results](../../../RESULTS.md) · [C++ & HIP](../../../PATCHES.md)**

[Study](../) · [C++ and HIP changes](kda.patch) · [Read limits](strix_kda.hpp) · [Tests](verify.cpp) · [Build guide](../METHOD.md)

The two GPUs exchange partial results at several points in each layer. While the data moves, a GPU can bring some of the next matrix into its cache. A larger read may save time later, but it can also delay the next operation. The projection and the expert router use different matrices, so this test gives them separate budgets.

## Controls

The [original profile](../../../models/glm53-flash/preset.json) selects layout 7. Both builds also include [the deployed Q6_K change](../../glm-q6/) with `STRIX_GLM_Q6_ROWS=1`. It reads up to 3 MiB from the next eligible matrix. The patch keeps the gather, the wait, the expert choices and the arithmetic in order. It caps each optional read at the size of the local weight slab.

| Setting | What changes |
| :-- | :-- |
| `STRIX_KDA_MIB` | Read at most 0 to 8 MiB before a projection. Zero skips the optional read. |
| `STRIX_ROUTER_MIB` | Set the same limit independently for the router. |
| `STRIX_KDA_STEP` | Read one 32-bit word every 1, 2, 4 or 8 aligned 16-byte vectors. By default the kernel loads full vectors. |
| `STRIX_KDA_GROUPS` | Use 10, 20, 40 or 80 groups of 256 threads. The default is 160 groups. |

## Full responses

Each comparison uses ten prompts with 320 generated tokens. `compiled` runs the patched binary with no overrides. Compare it with `base` to see the cost of switching binaries. The remaining rows use `compiled` as their control.

<!-- build-run -->
| Model | Profile | Before, tok/s | After, tok/s | Change | Faster | Matched |
| :-- | :-- | --: | --: | --: | --: | --: |
| GLM-5.3 Flash | `compiled` | 35.05 | 35.32 | +0.76% | 7/10 | 10/10 |
<!-- /build-run -->

<!-- full-runs -->
| Model | Profile | Before, tok/s | After, tok/s | Change | Faster | Matched |
| :-- | :-- | --: | --: | --: | --: | --: |
| GLM-5.3 Flash | `read6` | 35.32 | 35.42 | +0.27% | 8/10 | 10/10 |
| GLM-5.3 Flash | `read8` | 35.32 | 35.48 | +0.46% | 10/10 | 10/10 |
| GLM-5.3 Flash | `read1` | 35.32 | 35.23 | -0.26% | 1/10 | 10/10 |
| GLM-5.3 Flash | `skip` | 35.32 | 34.88 | -1.25% | 0/10 | 10/10 |
| GLM-5.3 Flash | `norouter` | 35.32 | 35.07 | -0.70% | 0/10 | 10/10 |
| GLM-5.3 Flash | `line3` | 35.32 | 35.34 | +0.05% | 6/10 | 10/10 |
| GLM-5.3 Flash | `line6` | 35.32 | 35.44 | +0.34% | 9/10 | 10/10 |
| GLM-5.3 Flash | `line8` | 35.32 | 35.41 | +0.25% | 7/10 | 10/10 |
<!-- /full-runs -->

`read1`, `read6` and `read8` change the projection budget only. `norouter` leaves the projection alone and skips router reads. `skip` removes both preliminary reads. The three `line` settings combine 40 groups with one word per 64 bytes and vary the projection budget.

## Both orders on GLM

We ran the shortlist in reverse order with the prompts reversed as well. Each row pools 20 answers per profile. The first table uses the original profile as its control.

<!-- gl-all -->
| Model | Profile | Before, tok/s | After, tok/s | Change | Faster | Matched |
| :-- | :-- | --: | --: | --: | --: | --: |
| GLM-5.3 Flash | `line6` | 35.16 | 35.43 | +0.74% | 20/20 | 20/20 |
| GLM-5.3 Flash | `read8` | 35.16 | 35.47 | +0.88% | 20/20 | 20/20 |
| GLM-5.3 Flash | `read6` | 35.16 | 35.41 | +0.71% | 19/20 | 20/20 |
| GLM-5.3 Flash | `compiled` | 35.16 | 35.33 | +0.47% | 17/20 | 20/20 |
<!-- /gl-all -->

These rows compare flags in the same patched binary against `compiled`.

<!-- gl-controls -->
| Model | Profile | Before, tok/s | After, tok/s | Change | Faster | Matched |
| :-- | :-- | --: | --: | --: | --: | --: |
| GLM-5.3 Flash | `line6` | 35.33 | 35.43 | +0.27% | 18/20 | 20/20 |
| GLM-5.3 Flash | `read8` | 35.33 | 35.47 | +0.41% | 20/20 | 20/20 |
| GLM-5.3 Flash | `read6` | 35.33 | 35.41 | +0.24% | 17/20 | 20/20 |
<!-- /gl-controls -->

`read8` led both passes. It reads up to 8 MiB before a projection and keeps the router at 3 MiB. In the same binary it improved the pooled rate by 0.41%. The larger change against `base` includes the difference between builds. We kept both comparisons separate.

## Reproduce

Select `laguna-q6` as the build for `base` and `laguna` for all the other profiles. Build the [Laguna variant](../METHOD.md) on both hosts. Select `glm53-flash` with the same [named profile](../profiles.json) on each rank. Check both logs for `STRIX_KDA_BUDGET` when a cap is set, and for `STRIX_KDA_READ` when the stride or the group count changes. Use `--family glm` for the benchmark and discard the warm-up.
