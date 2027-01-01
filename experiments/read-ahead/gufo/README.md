# Which weights should a GPU touch while it waits?

**[Home](../../../README.md) · [Experiments](../../../LAB.md) · [Results](../../../RESULTS.md) · [C++ & HIP](../../../PATCHES.md)**

[Flash Next](#flash-next) · [Muse Glimmer 1.5 30B](#muse-glimmer-15-30b) · [Reproduce](#reproduce)

[Study](../) · [HIP change](hint.patch) · [Reader settings](strix_hint.hpp) · [Tests](verify.cpp) · [Build guide](../METHOD.md)

Each GPU has a local weight buffer and receives a partial result from its peer. Some workgroups handle the incoming result. The others touch weights for the next operation. If several reads fetch data from the same cache line, the extra instructions may add work without bringing in more useful data.

The test changes these preliminary reads. The matrix operation still reads every weight it needs and uses the original arithmetic.

| Option | Effect |
| :-- | :-- |
| `STRIX_HINT_STEP` | Read one 32-bit word every 1, 2, 4 or 8 vectors of 16 bytes. With no override the original vector loop runs. |
| `STRIX_HINT_GROUPS` | Use 10, 20, 40 or 80 reader workgroups. The default is 40. |
| `STRIX_FFN_MIB` | Limit the range before the feed-forward operation to 1–8 MiB. |
| `STRIX_NEXT_MIB` | Limit the range after the experts to 1–8 MiB. |

## Flash Next

`compiled6` is the same patched Gufo RX4 executable with its original vector loop and a 6 MiB read limit. `step4` touches one word every 64 bytes. It won all ten comparisons for Q2 and all ten for Q4 in the first order. Changing the number of readers and shrinking the range before the experts hurt Q2 in these runs.

<!-- full-runs -->
| Model | Profile | Before, tok/s | After, tok/s | Change | Faster | Matched |
| :-- | :-- | --: | --: | --: | --: | --: |
| Qwen3.8 Flash Next Q2 | `step4` | 94.45 | 94.97 | +0.55% | 10/10 | 10/10 |
| Qwen3.8 Flash Next Q2 | `step2` | 94.45 | 94.36 | -0.10% | 4/10 | 10/10 |
| Qwen3.8 Flash Next Q2 | `groups20` | 94.45 | 94.03 | -0.44% | 1/10 | 10/10 |
| Qwen3.8 Flash Next Q2 | `ffn1-next6` | 94.45 | 93.34 | -1.18% | 0/10 | 10/10 |
| Qwen3.8 Flash Next Q2 | `ffn3-next8` | 94.45 | 93.61 | -0.89% | 0/10 | 10/10 |
| Qwen3.8 Flash Next Q2 | `step4-g20-ffn1` | 94.45 | 93.66 | -0.83% | 0/10 | 10/10 |
<!-- /full-runs -->

<!-- q4-runs -->
| Model | Profile | Before, tok/s | After, tok/s | Change | Faster | Matched |
| :-- | :-- | --: | --: | --: | --: | --: |
| Qwen3.8 Flash Next Q4 | `step4` | 79.04 | 79.46 | +0.53% | 10/10 | 10/10 |
| Qwen3.8 Flash Next Q4 | `step4-half` | 79.04 | 79.20 | +0.20% | 8/10 | 10/10 |
<!-- /q4-runs -->

Each row pools the time after the first token of ten 320-token responses. The matches require identical output digests, token counts and stop reasons. Test these settings on separate prompts before choosing a serving profile. For a transfer-dependent read limit, see the [payload experiment](../payload/).

## Muse Glimmer 1.5 30B

The [Muse preset](../../../models/muse-glimmer-15-30b/preset.json) sets a read budget of 4 MiB. During the feed-forward exchange each GPU reads the first budget from its local INT4 down projection and then up to twice that budget from the next offset. Before the next layer it reads twice the budget from the query matrix. These figures describe the ranges addressed. The step determines how many words the GPU touches in each range.

### Weight reads

The first rows use the original binary. `read1` through `read3` lower the budget in MiB. `compiled` switches to the patched build and keeps the original budget.

<!-- mu-build -->
| Model | Profile | Before, tok/s | After, tok/s | Change | Faster | Matched |
| :-- | :-- | --: | --: | --: | --: | --: |
| Muse Glimmer 1.5 30B | `read1` | 42.64 | 41.63 | -2.35% | 0/10 | 10/10 |
| Muse Glimmer 1.5 30B | `read2` | 42.64 | 42.08 | -1.32% | 0/10 | 10/10 |
| Muse Glimmer 1.5 30B | `read3` | 42.64 | 42.49 | -0.34% | 3/10 | 10/10 |
| Muse Glimmer 1.5 30B | `compiled` | 42.64 | 42.46 | -0.41% | 2/10 | 10/10 |
<!-- /mu-build -->

The next rows all use the patched binary. The four `step` profiles change the stride. `line20` and `line80` keep one word per 64 bytes and change the number of workgroups. `half` tests 20 groups with the original vector reads.

<!-- mu-step -->
| Model | Profile | Before, tok/s | After, tok/s | Change | Faster | Matched |
| :-- | :-- | --: | --: | --: | --: | --: |
| Muse Glimmer 1.5 30B | `step1` | 42.46 | 42.52 | +0.14% | 6/10 | 10/10 |
| Muse Glimmer 1.5 30B | `step2` | 42.46 | 42.64 | +0.41% | 7/10 | 10/10 |
| Muse Glimmer 1.5 30B | `step4` | 42.46 | 42.56 | +0.23% | 6/10 | 10/10 |
| Muse Glimmer 1.5 30B | `step8` | 42.46 | 42.65 | +0.43% | 7/10 | 10/10 |
| Muse Glimmer 1.5 30B | `line20` | 42.46 | 42.43 | -0.09% | 6/10 | 10/10 |
| Muse Glimmer 1.5 30B | `line80` | 42.46 | 42.52 | +0.13% | 6/10 | 10/10 |
| Muse Glimmer 1.5 30B | `half` | 42.46 | 42.41 | -0.13% | 5/10 | 10/10 |
<!-- /mu-step -->

### Cost of a draft

A verifier can check several proposed tokens in one pass. Each additional row costs time on both machines. The [Muse engine](../../../engines/muse/engine.patch) can choose how many tokens to propose using a cost per row. All three profiles here use the original binary and change only `GUFO_MS_TP_MUCOST`. The cost model affects draft length. The target model still decides which tokens to accept.

| Profile | Value | Estimated verification time for n rows |
| :-- | --: | --: |
| `draft1` | 1 | 48 + 0.60 × n ms |
| `draft2` | 2 | 48 + 0.94 × n ms |
| `draft3` | 3 | 48 + 1.28 × n ms |

The draft term stays at 10.9 ms. These are inputs to the policy. The table below reports the measured response rates.

<!-- mu-cost -->
| Model | Profile | Before, tok/s | After, tok/s | Change | Faster | Matched |
| :-- | :-- | --: | --: | --: | --: | --: |
| Muse Glimmer 1.5 30B | `draft1` | 42.64 | 42.69 | +0.13% | 6/10 | 10/10 |
| Muse Glimmer 1.5 30B | `draft2` | 42.64 | 42.70 | +0.14% | 7/10 | 10/10 |
| Muse Glimmer 1.5 30B | `draft3` | 42.64 | 42.63 | -0.03% | 5/10 | 10/10 |
<!-- /mu-cost -->

For each test, check `MS_MU_PREFETCH` on both hosts for the budget in bytes. When trying a new cost, check `MS_MU_COST` on the host that chooses the draft. The [profile list](../profiles.json) gives the exact settings.

### Both orders on Muse

We ran the shortlist in reverse order with the prompts reversed as well. Each row pools 20 answers per profile. The first table uses the original profile as its control.

<!-- mu-all -->
| Model | Profile | Before, tok/s | After, tok/s | Change | Faster | Matched |
| :-- | :-- | --: | --: | --: | --: | --: |
| Muse Glimmer 1.5 30B | `draft2` | 42.50 | 42.68 | +0.41% | 14/20 | 20/20 |
| Muse Glimmer 1.5 30B | `draft1` | 42.50 | 42.62 | +0.29% | 13/20 | 20/20 |
| Muse Glimmer 1.5 30B | `step8` | 42.50 | 42.66 | +0.38% | 14/20 | 20/20 |
| Muse Glimmer 1.5 30B | `step2` | 42.50 | 42.61 | +0.27% | 12/20 | 20/20 |
| Muse Glimmer 1.5 30B | `compiled` | 42.50 | 42.40 | -0.23% | 6/20 | 20/20 |
<!-- /mu-all -->

These rows compare flags in the same patched binary against `compiled`.

<!-- mu-controls -->
| Model | Profile | Before, tok/s | After, tok/s | Change | Faster | Matched |
| :-- | :-- | --: | --: | --: | --: | --: |
| Muse Glimmer 1.5 30B | `step8` | 42.40 | 42.66 | +0.60% | 14/20 | 20/20 |
| Muse Glimmer 1.5 30B | `step2` | 42.40 | 42.61 | +0.49% | 14/20 | 20/20 |
<!-- /mu-controls -->

`draft2` had the highest pooled rate. It keeps the original build and uses 0.94 ms per additional row. The strongest read setting was `step8`. Each won 14 of 20 comparisons with the original profile. Both matched all 20 responses.

### Combining the read stride with a different draft cost

We started from a fresh load for each of four profiles, then reversed both the profiles and the prompts. The tables use the same 20 responses from `stride-draft` and change only the comparison group.

**Separate settings against `base` in this round**

<!-- mix-recheck -->
| Model | Profile | Before, tok/s | After, tok/s | Change | Faster | Matched |
| :-- | :-- | --: | --: | --: | --: | --: |
| Muse Glimmer 1.5 30B | `step8` | 42.44 | 42.65 | +0.47% | 17/20 | 20/20 |
| Muse Glimmer 1.5 30B | `draft2` | 42.44 | 42.79 | +0.81% | 14/20 | 20/20 |
<!-- /mix-recheck -->

**Both changes against `base`.** The combined profile reads one 32-bit value every eighth 16-byte vector in the hint kernel. It also sets the extra verification cost to 0.94 ms per row.

<!-- mix-base -->
| Model | Profile | Before, tok/s | After, tok/s | Change | Faster | Matched |
| :-- | :-- | --: | --: | --: | --: | --: |
| Muse Glimmer 1.5 30B | `stride-draft` | 42.44 | 42.93 | +1.15% | 16/20 | 20/20 |
<!-- /mix-base -->

**Draft cost against `step8`.** The binary and read stride stay the same.

<!-- mix-build -->
| Model | Profile | Before, tok/s | After, tok/s | Change | Faster | Matched |
| :-- | :-- | --: | --: | --: | --: | --: |
| Muse Glimmer 1.5 30B | `stride-draft` | 42.65 | 42.93 | +0.67% | 14/20 | 20/20 |
<!-- /mix-build -->

**Patched binary against `draft2`.** Both use the same draft cost. This comparison includes rebuilding the engine.

<!-- mix-cost -->
| Model | Profile | Before, tok/s | After, tok/s | Change | Faster | Matched |
| :-- | :-- | --: | --: | --: | --: | --: |
| Muse Glimmer 1.5 30B | `stride-draft` | 42.79 | 42.93 | +0.34% | 15/20 | 20/20 |
<!-- /mix-cost -->

The combined profile beat the original on 16 of 20 responses and both individual settings on at least 14 of 20. All 20 outputs matched each control. Its median rose from 42.66 to 43.46 tok/s. Removing any one prompt and its repeat left the pooled change between +0.87% and +1.66%.

## Reproduce

Apply `gufo` to a fresh Gufo RX4 tree and build the binary on each host as shown in the [instructions](../METHOD.md). Choose a profile from [profiles.json](../profiles.json). For Qwen the startup marker is `STRIX_HINT_COVER` and for Muse it is `STRIX_HINT_LOCAL`. When the step or group count differs from the original, check that both logs report the expected step and group count.
