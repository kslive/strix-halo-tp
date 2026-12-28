# Qwen3.8 27B · read weights during the peer sum

[Study](../) · [Implementation](prime27.patch) · [Shape checks](strix27.hpp) · [Tests](verify.cpp) · [Other 27B kernels](../sliced/)

The two GPUs each contribute 5,120 FP32 values per token. For seven tokens that is 143,360 bytes, just above the original 128 KiB threshold for selecting the fast add. The `wide8` profile raises that threshold to 160 KiB so it covers up to eight tokens. It also enables fast addition and reads up to 8 MiB of local attention weights while the peer result arrives.

## Existing engine

The control is `base`. The two `read` profiles change only the read range. The last row also changes the add path. Each row covers the same ten 320-token responses, in one prompt order.

<!-- full-runs -->
| Model | Profile | Before, tok/s | After, tok/s | Change | Faster | Matched |
| :-- | :-- | --: | --: | --: | --: | --: |
| Qwen3.8 27B | `read3` | 34.841 | 35.032 | +0.55% | 10/10 | 10/10 |
| Qwen3.8 27B | `read8` | 34.841 | 35.108 | +0.77% | 9/10 | 10/10 |
| Qwen3.8 27B | `wide8` | 34.841 | 35.197 | +1.02% | 9/10 | 10/10 |
<!-- /full-runs -->

## Combined kernel

The [HIP change](prime27.patch) puts the peer addition and weight reads in the same kernel. The input must be one to eight complete rows. The kernel requires aligned buffers and nonoverlapping local and peer results. If the exchange is already in flight but the kernel cannot run, the fallback waits for that exchange and adds the result once.

These rows use a separate build, `compiled`, with the new kernel disabled as the control. Each variant reads up to 8 MiB and sets `STRIX_REDUCE27` to 20, 40 or 80 reader workgroups. The control does not set the 8 MiB limit, so these rows measure the combined effect. Both hosts logged the selected group count with a 143,360-byte result and an 8,388,608-byte read range.

<!-- fused -->
| Model | Profile | Before, tok/s | After, tok/s | Change | Faster | Matched |
| :-- | :-- | --: | --: | --: | --: | --: |
| Qwen3.8 27B | `fused20` | 34.849 | 35.156 | +0.88% | 10/10 | 10/10 |
| Qwen3.8 27B | `fused40` | 34.849 | 35.199 | +1.00% | 10/10 | 10/10 |
| Qwen3.8 27B | `fused80` | 34.849 | 35.172 | +0.93% | 9/10 | 10/10 |
<!-- /fused -->

The fastest combined kernel and `wide8` reached almost the same throughput in the first pass. Their controls differ. The measurements do not establish an advantage for the extra patch. We repeated `wide8` in reverse order against the original build.

<!-- wide -->
| Model | Profile | Before, tok/s | After, tok/s | Change | Faster | Matched |
| :-- | :-- | --: | --: | --: | --: | --: |
| Qwen3.8 27B | `wide8` | 34.819 | 35.208 | +1.12% | 19/20 | 20/20 |
<!-- /wide -->

## Reproduce

Use the [27B recipe](../../../models/qwen38-27b/) and [build guide](../METHOD.md). For the first table use the original Gufo build. For the second, apply `dense` to a fresh Gufo RX4 source tree before compiling. Check `STRIX_REDUCE27` on both hosts. The values after the marker give the group count, result bytes and weight bytes. The [matrix dispatch study](../sliced/) starts from a separate tree.

Each throughput figure pools the time after the first token. The last column requires matching output digests, token counts and stop reasons.
