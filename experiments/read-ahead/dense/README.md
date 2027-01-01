# Qwen3.8 27B · read weights during the peer sum

**[Home](../../../README.md) · [Experiments](../../../LAB.md) · [Results](../../../RESULTS.md) · [C++ & HIP](../../../PATCHES.md)**

[Existing engine](#existing-engine) · [Combined kernel](#combined-kernel) · [Cost of a DFlash verification](#cost-of-a-dflash-verification) · [Reproduce](#reproduce)

[Study](../) · [Implementation](prime27.patch) · [Shape checks](strix27.hpp) · [Tests](verify.cpp) · [Other 27B kernels](../sliced/)

The two GPUs each contribute 5,120 FP32 values per token. For seven tokens that is 143,360 bytes, just above the original 128 KiB threshold for selecting the fast add. The `wide8` profile raises that threshold to 160 KiB so it covers up to eight tokens. It also enables fast addition and reads up to 8 MiB of local attention weights while the peer result arrives.

## Existing engine

The control is `base`. The two `read` profiles change only the read range. The last row also changes the add path. Each row covers the same ten 320-token responses, in one prompt order.

<!-- full-runs -->
| Model | Profile | Before, tok/s | After, tok/s | Change | Faster | Matched |
| :-- | :-- | --: | --: | --: | --: | --: |
| Qwen3.8 27B | `read3` | 34.84 | 35.03 | +0.55% | 10/10 | 10/10 |
| Qwen3.8 27B | `read8` | 34.84 | 35.11 | +0.77% | 9/10 | 10/10 |
| Qwen3.8 27B | `wide8` | 34.84 | 35.20 | +1.02% | 9/10 | 10/10 |
<!-- /full-runs -->

## Combined kernel

The [HIP change](prime27.patch) puts the peer addition and weight reads in the same kernel. The input must be one to eight complete rows. The kernel requires aligned buffers and nonoverlapping local and peer results. If the exchange is already in flight but the kernel cannot run, the fallback waits for that exchange and adds the result once.

These rows use a separate build, `compiled`, with the new kernel disabled as the control. Each variant reads up to 8 MiB and sets `STRIX_REDUCE27` to 20, 40 or 80 reader workgroups. The control does not set the 8 MiB limit, so these rows measure the combined effect. Both hosts logged the selected group count with a 143,360-byte result and an 8,388,608-byte read range.

<!-- fused -->
| Model | Profile | Before, tok/s | After, tok/s | Change | Faster | Matched |
| :-- | :-- | --: | --: | --: | --: | --: |
| Qwen3.8 27B | `fused20` | 34.85 | 35.16 | +0.88% | 10/10 | 10/10 |
| Qwen3.8 27B | `fused40` | 34.85 | 35.20 | +1.00% | 10/10 | 10/10 |
| Qwen3.8 27B | `fused80` | 34.85 | 35.17 | +0.93% | 9/10 | 10/10 |
<!-- /fused -->

The fastest combined kernel and `wide8` reached almost the same throughput in the first pass. Their controls differ. The measurements do not establish an advantage for the extra patch. We repeated `wide8` in reverse order against the original build.

<!-- wide -->
| Model | Profile | Before, tok/s | After, tok/s | Change | Faster | Matched |
| :-- | :-- | --: | --: | --: | --: | --: |
| Qwen3.8 27B | `wide8` | 34.82 | 35.21 | +1.12% | 19/20 | 20/20 |
<!-- /wide -->

## Cost of a DFlash verification

The draft model proposes a block. The target checks it and can emit a correction when a proposal is wrong. Proposing more tokens helps when the target accepts enough of them to cover the extra work. In the 27B controller the C++ setting `GUFO_MS_TP_DRAFT_COST` scales the estimated **additional** cost of checking a longer block. Both ranks use the same value and the same acceptance history. The target still checks the proposals.

We traced one `wide8` run on two GPUs. We paired all 1,135 calls by sequence number and checked that both ranks reported the same width and number of emitted tokens. The warm-up emitted one token. The next ten responses emitted 320 each. We excluded the warm-up, the first call of each response and calls with fewer than eight slots left. That left **1,100 cycles**.

| Draft tokens | Cycles | Rank 0, ms | Rank 1, ms | Slower rank, ms |
| --: | --: | --: | --: | --: |
| 1 | 6 | 72.371 | 72.299 | 72.371 |
| 2 | 53 | 75.060 | 74.997 | 75.060 |
| 3 | 235 | 76.838 | 76.783 | 76.858 |
| 4 | 435 | 79.186 | 79.127 | 79.205 |
| 5 | 122 | 82.139 | 82.059 | 82.139 |
| 6 | 186 | 85.462 | 85.317 | 85.479 |
| 7 | 63 | 88.736 | 88.652 | 88.736 |

The last column is the median of the slower rank in each cycle. For shallow contexts the controller starts with relative costs of 1.000, 1.020, 1.045, 1.080, 1.140, 1.200 and 1.290. We fitted a line to the last column against the excess over 1.000. We excluded widths with fewer than 12 cycles and capped each weight at 80 cycles. The slope divided by the intercept was 0.678, suggesting **68%** of the original penalty. The weighted root mean square residual was 0.498 ms. This percentage sets a cost in the policy. We measure the actual rate change separately with tracing disabled.

<details>
<summary>Recompute the cost estimate</summary>

[Paired cycles](paired.txt) · [C++ estimator](cycle27.cpp) · [Expected output](cycle27.txt)

Each line contains four integers. They give the anchor plus draft count, the number of emitted tokens, and each rank's duration in microseconds. The first call can emit one extra token from prefill.

~~~bash
cd experiments/read-ahead/dense
c++ -std=c++20 -O2 cycle27.cpp -o cycle27
./cycle27 --check
./cycle27 --session < paired.txt | cmp - cycle27.txt
~~~

To collect a new trace, start both ranks with `wide8` and set `GUFO_MS_TP_TIMING=1` on both for this diagnostic only. Send the one-token warm-up, then the ten forward prompts with a 320-token limit. Stop before the reverse pass. Isolate the two server logs for this one session and run the following in a fresh directory with the [compiled estimator](cycle27.cpp).

~~~bash
(
  set -eu
  for rank in 0 1; do
    awk '$1=="MS_TIMING" && NF==6 && $4==0 && $6==0 {print $2,$3,$5}' "rank$rank.log" > "timing$rank"
  done
  paste timing0 timing1 | awk 'NF != 6 || $1 != $4 || $2 != $5 { exit 1 } { print $1,$2,$3,$6 }' > paired.local
  ./cycle27 --session < paired.local
)
~~~

</details>

### Full answers without instrumentation

The number after `draft-` gives the percentage of the extra time that the controller charges for a longer draft. The original controller uses 100%. Every profile here uses the same `wide8` flags, binary and model. The first table shows the initial ten prompts against `wide8`.

<!-- penalty -->
| Model | Profile | Before, tok/s | After, tok/s | Change | Faster | Matched |
| :-- | :-- | --: | --: | --: | --: | --: |
| Qwen3.8 27B | `draft-30` | 35.20 | 34.40 | -2.27% | 2/10 | 10/10 |
| Qwen3.8 27B | `draft-50` | 35.20 | 34.71 | -1.39% | 3/10 | 10/10 |
| Qwen3.8 27B | `draft-68` | 35.20 | 34.81 | -1.11% | 2/10 | 10/10 |
| Qwen3.8 27B | `draft-85` | 35.20 | 34.82 | -1.08% | 2/10 | 10/10 |
| Qwen3.8 27B | `draft-130` | 35.20 | 34.93 | -0.79% | 5/10 | 10/10 |
<!-- /penalty -->

We then ran the shortlist in reverse order with the prompts reversed. These 20-response comparisons isolate the penalty change against `wide8`.

<!-- penalty-again -->
| Model | Profile | Before, tok/s | After, tok/s | Change | Faster | Matched |
| :-- | :-- | --: | --: | --: | --: | --: |
| Qwen3.8 27B | `draft-130` | 35.11 | 34.97 | -0.40% | 11/20 | 20/20 |
| Qwen3.8 27B | `draft-85` | 35.11 | 34.79 | -0.90% | 4/20 | 20/20 |
| Qwen3.8 27B | `draft-68` | 35.11 | 34.73 | -1.07% | 4/20 | 20/20 |
<!-- /penalty-again -->

The next table compares the same profiles with the original `base` profile. It includes the cost policy, read-ahead and the peer sum.

<!-- penalty-base -->
| Model | Profile | Before, tok/s | After, tok/s | Change | Faster | Matched |
| :-- | :-- | --: | --: | --: | --: | --: |
| Qwen3.8 27B | `draft-130` | 34.70 | 34.97 | +0.77% | 13/20 | 20/20 |
| Qwen3.8 27B | `draft-85` | 34.70 | 34.79 | +0.26% | 8/20 | 20/20 |
| Qwen3.8 27B | `draft-68` | 34.70 | 34.73 | +0.09% | 9/20 | 20/20 |
<!-- /penalty-base -->

The original `wide8` controller kept the best pooled rate, 35.109 tok/s. The fitted 68% penalty fell 1.07% behind it on the full answers. The 130% policy came closest by total time, down 0.39%. The 85% policy had the highest median, 33.975 against 33.826 tok/s, but won only four of twenty requests against `wide8`. Output digests matched in every comparison. The [GPU workgroup tests](../sliced/) also check the effect of combining both changes.

## Reproduce

Use the [27B recipe](../../../models/qwen38-27b/) and [build guide](../METHOD.md). For the first table use the original Gufo build. For the second, apply `dense` to a fresh Gufo RX4 source tree before compiling. Check `STRIX_REDUCE27` on both hosts. The values after the marker give the group count, result bytes and weight bytes. The [matrix dispatch study](../sliced/) starts from a separate tree.

Each throughput figure pools the time after the first token. The last column requires matching output digests, token counts and stop reasons.
