# Which weights should a GPU touch while it waits?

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
| Qwen3.8 Flash Next Q2 | `step4` | 94.451 | 94.971 | +0.55% | 10/10 | 10/10 |
| Qwen3.8 Flash Next Q2 | `step2` | 94.451 | 94.356 | -0.10% | 4/10 | 10/10 |
| Qwen3.8 Flash Next Q2 | `groups20` | 94.451 | 94.033 | -0.44% | 1/10 | 10/10 |
| Qwen3.8 Flash Next Q2 | `ffn1-next6` | 94.451 | 93.339 | -1.18% | 0/10 | 10/10 |
| Qwen3.8 Flash Next Q2 | `ffn3-next8` | 94.451 | 93.607 | -0.89% | 0/10 | 10/10 |
| Qwen3.8 Flash Next Q2 | `step4-g20-ffn1` | 94.451 | 93.664 | -0.83% | 0/10 | 10/10 |
<!-- /full-runs -->

<!-- q4-runs -->
| Model | Profile | Before, tok/s | After, tok/s | Change | Faster | Matched |
| :-- | :-- | --: | --: | --: | --: | --: |
| Qwen3.8 Flash Next Q4 | `step4` | 79.042 | 79.464 | +0.53% | 10/10 | 10/10 |
| Qwen3.8 Flash Next Q4 | `step4-half` | 79.042 | 79.200 | +0.20% | 8/10 | 10/10 |
<!-- /q4-runs -->

Each row pools the time after the first token of ten 320-token responses. The matches require identical output digests, token counts and stop reasons. Test these settings on separate prompts before choosing a serving profile. For a transfer-dependent read limit, see the [payload experiment](../payload/).

## Reproduce

Apply `gufo` to a fresh Gufo RX4 tree and build the binary on each host as shown in the [instructions](../METHOD.md). Choose a profile from [profiles.json](../profiles.json). For Qwen the startup marker is `STRIX_HINT_COVER` and for Muse it is `STRIX_HINT_LOCAL`. When the step or group count differs from the original, check that both logs report the expected step and group count.
