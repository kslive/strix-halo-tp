# DeepSeek · Read-ahead for the shared FFN down projection

**[Русский](README.ru.md) · [Home](../../../README.md) · [Experiments](../../../LAB.md) · [Results](../../../RESULTS.md) · [C++ & HIP](../../../PATCHES.md)**

[Measurements](../) · [Patch](exchange.patch) · [Modes](strix_mid.hpp)

Mode **2** led the modified configurations at **45.53 tok/s** pooled, compared with 44.94 for the control (+1.31%). It won 15 of 20 paired comparisons. All responses matched. The two passes gave +1.69% and +0.93%. It won in both orders on 6 of 10 tasks.

Both ranks send the shared and routed activations in one buffer. The shared down projection runs first after the exchange. While the other rank prepares its data, the existing Qwen4 ROCm kernel reads a prefix of that projection’s weights. It leaves them unchanged and never polls the arrival flag. All modes keep an 8 MiB limit at the three previously tested sites.

| Mode | Bytes read per exchange | Workgroups |
|---:|---:|---:|
| 0 | 0 | 0 |
| 1 | 2,097,152 | 80 |
| 2 | 4,194,304 | 80 |
| 3 | 6,266,880 | 80 |
| 4 | 6,266,880 | 40 |
| 5 | 6,266,880 | 160 |

The last three sizes reflect the actual matrix on the first observed call on each rank. Other weights can change those sizes. Mode 0 keeps the original gather. All modes use it for unsupported shapes, formats or residency. Once a window is reserved, the exchange runs exactly once.

## Reproduce

From the repository root, point `G` to a clean [Gufo RX4](../../../engines/gufo/rx4.patch) tree. The script applies width selection, read-ahead, first-token agreement and this patch.

```bash
D=experiments/deepseek-overlap/mid
bash "$D/check.sh" --cpu
bash "$D/apply.sh" "$G"
```

Then [build Gufo](../../../docs/BUILD.md). Use the same settings on both ranks and replace 0 with the mode number.

`--ds-width 2 --ds-ahead 4 --ds-mid 0`

The [CPU test](check_mid.cpp) runs 1,418,745 checks for bounds, alignment and mode selection. The [results](../streams.json) include input and output lengths, first and last token times and each response digest. The repeat reverses both the mode and task order.
