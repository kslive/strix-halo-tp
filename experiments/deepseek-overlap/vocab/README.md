# DeepSeek · Pipelining the vocabulary projection

**[Русский](README.ru.md) · [Home](../../../README.md) · [Experiments](../../../LAB.md) · [Results](../../../RESULTS.md) · [C++ & HIP](../../../PATCHES.md)**

[Measurements](../) · [Patch](projection.patch) · [Handshake](strix_vocab.hpp)

Keep mode 0 for serving. Splitting the vocabulary in half (mode 1) moved pooled throughput from **44.67 to 44.81 tok/s**. The first run gained 1.26% and the reverse run lost 0.61%. Only two of ten prompts ran faster in both orders. Across both runs, code lost 1.02% and prose gained 0.89%.

All 100 outputs matched the reference. We used the mode order `1 3 0 2 4` on the forward suite and `4 2 0 3 1` on the reverse suite. Both ranks exercised all four split modes at each block size from two to five rows.

The last projection covers 129,280 possible tokens. Rank 0 owns 64,768 Q6_K rows and rank 1 owns 64,512. After finishing the first block, each GPU starts its transfer and computes another block in separate storage. It waits for the transfer before consuming the result. A single scatter restores the original vocabulary order.

Both ranks must agree using an unused draft slot after the last proposed token. A full five-token proposal, incompatible weights, unmatched modes or a peer without this patch keep the stock gather. All scores stay in FP32. Sampling rules and random number state are unchanged.

| Mode | First block | Second block | Remainder |
|---:|---:|---:|---:|
| 0 | all | — | — |
| 1 | 32 256 | 32 512 / 32 256 | — |
| 2 | 43 008 | 21 760 / 21 504 | — |
| 3 | 48 384 | 16 384 / 16 128 | — |
| 4 | 32 256 | 21 504 | 11 008 / 10 752 |

Pairs of values are for ranks 0 and 1. Each mode runs ten 320-token tasks in a single stream at zero temperature with thinking off. See the [comparison table](../) and [raw timings](../streams.json).

## Reproduce

From the repository root, set `G` to a clean [Gufo RX4](../../../engines/gufo/rx4.patch) source tree and `B` to its build directory. The script applies width selection, read-ahead, first-token agreement and vocabulary partitioning. Use a fresh checkout for this experiment.

```bash
D=experiments/deepseek-overlap/vocab
bash "$D/check.sh" --cpu
bash "$D/apply.sh" "$G"
```

Follow the [Gufo build guide](../../../docs/BUILD.md). Use only the script above for the optional patches. After the build, run the GPU check on both systems. Use matching flags on both ranks. Replace 0 with the mode from the table.

```bash
bash "$D/check.sh" --gpu "$G" "$B"
```

`--ds-width 2 --ds-ahead 4 --ds-vocab 0`

The CPU test covers 147,456 handshake cases, buffer bounds and the order of 7,239,680 values. The [GPU test](check_vocab.hip.cpp) uses synthetic weights and the original Gufo kernels. Two seeds on each of two GPUs cover 28,958,720 values and 32,512 guard words in total. The two-host response test covers the actual network exchange separately.
