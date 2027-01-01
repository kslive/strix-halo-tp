# DeepSeek · Split FFN transfers with read-ahead

**[Русский](README.ru.md) · [Home](../../../README.md) · [Experiments](../../../LAB.md) · [Results](../../../RESULTS.md) · [C++ & HIP](../../../PATCHES.md)**

[Measurements](../) · [Patch](combined.patch) · [Handshake](../strix_split.hpp)

Mode **2** led the modified configurations at **45.83 tok/s** pooled, compared with 44.93 for the control (+2.01%). It won 18 of 20 paired comparisons. All responses matched. The two passes gave +1.97% and +2.06%. It won in both orders on 8 of 10 tasks.

Both ranks read ahead by up to 8 MiB at each of three sites. At the fourth site, mode 0 transfers shared and routed activations together. Mode 1 starts the shared transfer before computing the routed activations, then starts the routed transfer before finishing the shared one. Mode 2 waits for the shared transfer to finish before starting the second one. Modes 3 and 4 restrict mode 1 to two or three rows and four or five rows, respectively. This can trade an extra transfer for less waiting.

The ranks negotiate the schedule through a spare draft slot. Sampled blocks, full blocks without a free slot and conflicting settings keep the original transfer. The split path uses two buffers and waits for both operations before reusing them.

## Reproduce

From the repository root, set `G` to a clean [Gufo RX4](../../../engines/gufo/rx4.patch) tree. The script applies width selection, read-ahead, first-token agreement and a compatible split transfer.

```bash
D=experiments/deepseek-overlap/combined
bash "$D/../check.sh" --sanitizers
bash "$D/apply.sh" "$G"
```

Then [build Gufo](../../../docs/BUILD.md). Use the same settings on both ranks and replace 0 with the mode number.

`--ds-width 2 --ds-ahead 4 --ds-split-ahead 0`

The [handshake test](../check_split.cpp) covers 147,456 cases. The second pass reverses both the mode and task order. The [data](../streams.json) include timings, lengths and digests. Each comparison covers 20 pairs from 10 distinct prompts at temperature zero.
