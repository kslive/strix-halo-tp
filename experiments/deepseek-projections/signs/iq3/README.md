# DeepSeek · IQ3_XXS weight lookups

**[Русский](README.ru.md) · [Home](../../../../README.md) · [Experiments](../../../../LAB.md) · [Results](../../../../RESULTS.md) · [C++ & HIP](../../../../PATCHES.md)**

[Sign recovery](../) · [Kernel selection](../dispatch/)

In the 40-layer checkpoint tested here, IQ3_XXS appears in 20 expert down projections and 15 gate/up pairs. We tested five ways to stage its lookup tables while preserving the original accumulation order.

| Mode | Staged data | Local bytes¹ |
|:--|:--|--:|
| bytes | Four packed byte lanes and a per-byte sign mask | 2,048 |
| half | Exactly representable FP16 magnitudes with masks per pair | 4,096 |
| compact | The same FP16 data with one 32-bit mask for eight signs | 2,560 |
| wide | 32-bit magnitudes and masks | 8,192 |
| reuse | The half layout with decoded values reused across columns | 4,096 |

¹ Local storage counts the two tables per workgroup. The FP16 path stores small integers exactly. Products and accumulation stay in FP32. The [CPU test](check_signs.cpp) enumerates all 256 × 256 × 128 combinations per variant. CPU and GPU share the [same C++ implementation](strix_iq3.hpp).

## Comparison with the original kernel

Each variant has [160 per-case medians](medians.csv). Each cell gives the sum of reference times divided by the sum of variant times, minus one, and the number of cases with lower latency. Positive percentages indicate a gain. The combined row pools independent kernel measurements on two GPUs.

| GPU | bytes | half | compact | wide | reuse |
|:--|--:|--:|--:|--:|--:|
| Both | +0.54% · 76/160 | -6.92% · 13/160 | -0.21% · 63/160 | -48.35% · 0/160 | -10.18% · 0/160 |
| GPU 1 | +0.46% · 36/80 | -6.88% · 6/80 | -0.29% · 29/80 | -48.27% · 0/80 | -10.19% · 0/80 |
| GPU 2 | +0.63% · 40/80 | -6.97% · 7/80 | -0.13% · 34/80 | -48.44% · 0/80 | -10.17% · 0/80 |

All **53,452,800** checked 32-bit values matched the reference on the two GPUs. The packed byte kernel won all 16 cases for gate/up with two tokens. Its gain **on that operation was 3.09%**. Applying it to every size yielded just 0.54% overall.

## Selection by batch size

We set the rule before measuring. For a given operation and token count, a candidate needs at least 14 wins in 16 cases, a gain of at least 1% overall and at least 0.5% for every GPU and seed combination. No case may lose more than 2%. The lowest sum of medians wins among eligible variants. Other shapes retain the original kernel (base).

| Projection | Tokens | Chosen | Change | Wins |
|:--|--:|:--|--:|--:|
| Down | 2 | base | — | — |
| Down | 3 | base | — | — |
| Down | 4 | base | — | — |
| Down | 5 | base | — | — |
| Down | 6 | base | — | — |
| Gate/up | 2 | bytes | +3.09% | 16/16 |
| Gate/up | 3 | base | — | — |
| Gate/up | 4 | base | — | — |
| Gate/up | 5 | base | — | — |
| Gate/up | 6 | base | — | — |

## Reproduce

Use the [shared protocol](../). Set `G` to a clean Gufo checkout and `A` and `B` to the two output directories. Run the checks on each GPU. Collect both sets of timings on one host for the last two commands.

~~~bash
D=experiments/deepseek-projections/signs
mkdir -p work
bash "$D/check.sh" --iq3 --sanitizers "$G" work/iq3-cpu
bash "$D/check.sh" --iq3 --hip "$G" work/iq3-gpu
c++ -std=c++20 -O2 "$D/summarize.cpp" -o work/summarize
work/summarize --iq3 "$A/access-0.tsv" "$A/access-104729.tsv" \
  "$B/access-0.tsv" "$B/access-104729.tsv" > work/iq3.csv
~~~
