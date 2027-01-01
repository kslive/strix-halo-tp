# Qwen3.8 27B on two GPUs

**[Home](../../../README.md) · [Experiments](../../../LAB.md) · [Results](../../../RESULTS.md) · [C++ & HIP](../../../PATCHES.md)**

[Q5_K results](#q5_k-results) · [IQ4_XS results](#iq4_xs-results) · [Complete responses](#complete-responses) · [Reproduce](#reproduce)

[Study](../) · [Measured grids](RESULTS.md) · [Q5_K timings](samples.txt) · [IQ4_XS grids](IQ4.md) · [Dispatch](strix_sliced.hpp) · [Patch](sliced.patch)

Splitting a 17,408-wide feed-forward layer in half gives each GPU 8,704 channels. The best grid for a full layer may leave the last wave on a smaller matrix underused. The patch selects existing Q5_K kernels for three shapes and IQ4_XS kernels for four more. It keeps the 32-lane reduction, tensor format, token order and FP32 output.

## Q5_K results

Each entry is the median of four rounds with 240 launches per round. Gain compares kernel rates at the same shape. These figures measure only matrix multiplication. See the [full response tests](../) for end-to-end speed.

| Matrix, M × K | Tokens | Schedule | GPU 1 gain | GPU 2 gain |
| :-- | --: | :-- | --: | --: |
| 8,704 × 5,120 | 5 | `w8r2` | +8.72% | +5.10% |
| 8,704 × 5,120 | 3 | `r4t2` | +2.83% | +1.14% |
| 5,120 × 8,704 | 5 | `r4` | +2.55% | +1.26% |

The first row also gained 5.63% and 5.05% in the shorter 40-launch run. All ten schedules, including regressions and four-token controls, are in [RESULTS.md](RESULTS.md). The reference uses 16 waves of 32 lanes, three rows per wave and one tile. `w8r2` uses eight waves and two rows per wave. `r4` uses 16 waves and four rows. `r4t2` processes two tiles.

| Profile | Change from `wide8` |
| :-- | :-- |
| `slice-control` | Same build as the other seven profiles, dispatch disabled |
| `slice-five` | First row only |
| `slice-mixed` | All three rows |
| `slice-tile` | Use `r4t2` for the first row as well |
| `iq-two` | First two IQ4_XS rows below |
| `iq-four` | All four IQ4_XS rows below |
| `both-lite` | `slice-five` and `iq-two` |
| `both-full` | `slice-mixed` and `iq-four` |

The [selector](strix_sliced.hpp) also requires the paired decoder. Every other shape falls back. Each GPU reports `STRIX_FFN27` once for each selected batch size and grid.

## IQ4_XS results

The second selector uses the paired Linux dispatch in `verify_gemm_27b.hip`. It keeps 32-lane reductions and changes how much work each wave performs. These schedules were faster on both GPUs in both runs. Rates below use 240 launches per round.

| Matrix, M × K | Tokens | Schedule | GPU 1 gain | GPU 2 gain |
| :-- | --: | :-- | --: | --: |
| 8,704 × 5,120 | 3 | `w8r2` | +4.83% | +2.28% |
| 8,704 × 5,120 | 6 | `w8r4` | +8.70% | +7.60% |
| 8,704 × 5,120 | 7 | `w8r4s1` | +3.52% | +1.36% |
| 5,120 × 8,704 | 5 | `w16r4s1` | +0.96% | +2.91% |

`STRIX_IQ27=1` selects the first two rows. Mode 2 also enables the last two. The suffix `s1` computes a single token per inner step. For each shape, the reference follows the existing tiled selector or generic fallback. A schedule identical to that reference serves as a timing control where available. The [full comparison](IQ4.md) includes all 1,536 [measurements](iq4.txt).

The harness disables SLP vectorization for both formats. The original engine build uses that option for the generic path and the compiler default for the tiled path. Full response tests include this difference. The microbenchmark is for choosing candidates.

## Complete responses

Each row compares a dispatch policy with `slice-control` in the same build. Both use the `wide8` settings. Each rate covers ten 320-token responses in the first order. We exclude the first token from both the token count and the elapsed decode time. A match requires the same output digest, token count and stop reason. Use the [two-order test](../) to compare the shortlisted profiles with the original build.

<!-- full-runs -->
| Model | Profile | Before, tok/s | After, tok/s | Change | Faster | Matched |
| :-- | :-- | --: | --: | --: | --: | --: |
| Qwen3.8 27B | `slice-five` | 35.24 | 35.20 | -0.12% | 3/10 | 10/10 |
| Qwen3.8 27B | `slice-mixed` | 35.24 | 35.19 | -0.13% | 2/10 | 10/10 |
| Qwen3.8 27B | `slice-tile` | 35.24 | 35.15 | -0.24% | 1/10 | 10/10 |
| Qwen3.8 27B | `iq-two` | 35.24 | 35.24 | +0.01% | 5/10 | 10/10 |
| Qwen3.8 27B | `iq-four` | 35.24 | 35.18 | -0.16% | 3/10 | 10/10 |
| Qwen3.8 27B | `both-lite` | 35.24 | 35.20 | -0.12% | 3/10 | 10/10 |
| Qwen3.8 27B | `both-full` | 35.24 | 35.24 | -0.01% | 4/10 | 10/10 |
<!-- /full-runs -->

### Both orders

We repeated the same prompts in reverse and reversed the order of the shortlisted profiles. Each row represents 20 responses per profile. First, we repeated the [original comparison](../dense/) between `base` and `wide8` on the unmodified binary.

<!-- stock-again -->
| Model | Profile | Before, tok/s | After, tok/s | Change | Faster | Matched |
| :-- | :-- | --: | --: | --: | --: | --: |
| Qwen3.8 27B | `wide8` | 34.68 | 35.05 | +1.06% | 20/20 | 20/20 |
<!-- /stock-again -->

Next we changed binaries and left the new dispatch rules disabled. The reference here is `wide8`.

<!-- patched-build -->
| Model | Profile | Before, tok/s | After, tok/s | Change | Faster | Matched |
| :-- | :-- | --: | --: | --: | --: | --: |
| Qwen3.8 27B | `slice-control` | 35.05 | 35.10 | +0.13% | 15/20 | 20/20 |
<!-- /patched-build -->

Finally, we enabled the shortlisted dispatch rules against `slice-control` in the same binary. We checked the kernel selection logs on both hosts.

<!-- short-kernels -->
| Model | Profile | Before, tok/s | After, tok/s | Change | Faster | Matched |
| :-- | :-- | --: | --: | --: | --: | --: |
| Qwen3.8 27B | `both-full` | 35.10 | 35.21 | +0.33% | 12/20 | 20/20 |
| Qwen3.8 27B | `iq-two` | 35.10 | 35.13 | +0.08% | 9/20 | 20/20 |
<!-- /short-kernels -->

`both-full` had the highest pooled rate. The change against `slice-control` was close to zero in the first order and larger on the return pass. The kernel-only gains above do not carry over to whole answers at the same scale.

### Combining GPU workgroups and draft length

We ran six profiles on fresh loads, then repeated the test with both profile order and prompt order reversed. Each comparison covers 20 matched prompts per profile. All five candidates use [`wide8`](../dense/). The number in each name sets the [verification cost](../dense/#full-answers-without-instrumentation) as a percentage of the original penalty. Both new profiles use the Q5_K and IQ4_XS workgroups from `both-full`.

**Separate settings against `base` in this round**

<!-- mix-recheck -->
| Model | Profile | Before, tok/s | After, tok/s | Change | Faster | Matched |
| :-- | :-- | --: | --: | --: | --: | --: |
| Qwen3.8 27B | `both-full` | 34.69 | 35.14 | +1.29% | 20/20 | 20/20 |
| Qwen3.8 27B | `draft-85` | 34.69 | 34.74 | +0.12% | 8/20 | 20/20 |
| Qwen3.8 27B | `draft-130` | 34.69 | 34.90 | +0.59% | 13/20 | 20/20 |
<!-- /mix-recheck -->

**Complete change compared with `base`**

<!-- mix-base -->
| Model | Profile | Before, tok/s | After, tok/s | Change | Faster | Matched |
| :-- | :-- | --: | --: | --: | --: | --: |
| Qwen3.8 27B | `both-85` | 34.69 | 34.78 | +0.26% | 8/20 | 20/20 |
| Qwen3.8 27B | `both-130` | 34.69 | 34.93 | +0.68% | 13/20 | 20/20 |
<!-- /mix-base -->

**Only the penalty changes.** The control is `both-full` with its standard penalty.

<!-- mix-build -->
| Model | Profile | Before, tok/s | After, tok/s | Change | Faster | Matched |
| :-- | :-- | --: | --: | --: | --: | --: |
| Qwen3.8 27B | `both-85` | 35.14 | 34.78 | -1.02% | 4/20 | 20/20 |
| Qwen3.8 27B | `both-130` | 35.14 | 34.93 | -0.60% | 11/20 | 20/20 |
<!-- /mix-build -->

**Only the engine build and workgroups change.** The first comparison uses `draft-85` as its control. The second uses `draft-130`.

<!-- mix-cost85 -->
| Model | Profile | Before, tok/s | After, tok/s | Change | Faster | Matched |
| :-- | :-- | --: | --: | --: | --: | --: |
| Qwen3.8 27B | `both-85` | 34.74 | 34.78 | +0.14% | 14/20 | 20/20 |
<!-- /mix-cost85 -->

<!-- mix-cost130 -->
| Model | Profile | Before, tok/s | After, tok/s | Change | Faster | Matched |
| :-- | :-- | --: | --: | --: | --: | --: |
| Qwen3.8 27B | `both-130` | 34.90 | 34.93 | +0.09% | 13/20 | 20/20 |
<!-- /mix-cost130 -->

**Two penalties in the same patched build.** The control is `both-85`.

<!-- mix-separate -->
| Model | Profile | Before, tok/s | After, tok/s | Change | Faster | Matched |
| :-- | :-- | --: | --: | --: | --: | --: |
| Qwen3.8 27B | `both-130` | 34.78 | 34.93 | +0.42% | 12/20 | 20/20 |
<!-- /mix-separate -->

We kept the standard penalty for the next tests. With the new workgroups, the 85% penalty raised the median from 33.89 to 34.05 tok/s but won only four of twenty requests and took 1.03% more total decode time. The 130% penalty also reduced pooled throughput. At the standard penalty, `both-full` beat `base` on all 20 responses in this repeat. All output digests matched.

## Reproduce

For the engine, apply `sliced` to a fresh Gufo RX4 tree with [the patch helper](../METHOD.md). The standalone [HIP test](shape.hip) only needs the original kernels. Add `-DSTRIX_IQ4=1` to test IQ4_XS instead of Q5_K. Use the engine compiler and architecture.

```bash
testdir=experiments/read-ahead/sliced
hipcc -std=c++20 -O3 -fno-slp-vectorize --offload-arch=gfx1151 \
    -DENGINE_ENABLE_HIP=1 -I"$SRC_DIR/gufo-rx4" -I"$SRC_DIR/gufo-rx4/include" \
    "$testdir/shape.hip" -o shape
./shape 40
./shape 240
```

Run on each idle GPU. Synthetic weight buffers rotate through at least 128 MiB of registered read-only host memory. Each round alternates schedule order. Before timing, the harness compares every FP32 output bit with the reference and checks guards on both sides. A separate FP64 calculation checks six output rows per token. A 53 × 768 case tests incomplete tiles without timing them.

Each numeric row of [samples.txt](samples.txt) prefixes the program output with the launch count and GPU number, followed by M, K, token count, zero-based round, schedule, microseconds and decimal GB/s of weight data. This bandwidth estimate counts each stored weight byte once. It does not measure bus traffic.

```bash
c++ -O2 -std=c++20 "$testdir/compare.cpp" -o compare
./compare < "$testdir/samples.txt" > report.md
cmp report.md "$testdir/RESULTS.md"
./compare iq4 < "$testdir/iq4.txt" > iq4.md
cmp iq4.md "$testdir/IQ4.md"
```
