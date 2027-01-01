# DeepSeek · decoding signs on Radeon 8060S

**[Русский](README.ru.md) · [Home](../../../README.md) · [Experiments](../../../LAB.md) · [Results](../../../RESULTS.md) · [C++ & HIP](../../../PATCHES.md)**

[Projections](../) · [Model](../../../models/deepseek-v41-flash/) · [IQ3_XXS](iq3/) · [Kernel selection](dispatch/)

IQ2_XXS, IQ2_XS and IQ3_XXS encode eight signs with seven bits. The eighth bit makes the population count even. A [C++ function](strix_signs.hpp) reconstructs it in a register. The [accessors](strix_access.hpp) let us change where the GPU reads magnitudes and signs independently.

| Mode | Magnitudes | Signs |
|:--|:--|:--|
| base | Original Gufo kernel | Original Gufo kernel |
| lds | Workgroup memory | Workgroup memory |
| parity | Workgroup memory | Population count |
| direct | Original table | Original table |
| both | Original table | Population count |
| global | Workgroup memory | Original table |

The `lds` control repeats the original memory accesses through the new template to isolate the cost of the template itself. This experiment measures the expert matrix products only. It cannot establish a change in end-to-end generation speed.

## Comparison with the original kernel

Each variant has [400 per-case medians](medians.csv). Each cell gives the sum of reference times divided by the sum of variant times, minus one, and the number of cases with lower latency. Positive percentages indicate a gain. The combined row pools independent kernel measurements on two GPUs.

| GPU | lds | parity | direct | both | global |
|:--|--:|--:|--:|--:|--:|
| Both | +0.04% · 188/400 | -0.56% · 235/400 | -5.86% · 13/400 | -4.01% · 70/400 | -2.82% · 22/400 |
| GPU 1 | +0.05% · 95/200 | -0.54% · 114/200 | -5.74% · 7/200 | -3.92% · 34/200 | -2.73% · 13/200 |
| GPU 2 | +0.03% · 93/200 | -0.57% · 121/200 | -5.97% · 6/200 | -4.09% · 36/200 | -2.92% · 9/200 |

Across the four runs on two GPUs with two seeds, all **123,494,400** checked 32-bit values matched the reference. Reconstructing signs in a register lost 0.56% overall. For **IQ2_XXS down** alone (format 16, gate = 0) it won all 80 comparisons and improved throughput by **3.57%**. The cost on wide gate/up batches outweighs that gain.

## Reproduction

Prepare Gufo using the [build guide](../../../docs/BUILD.md) and point `G` to a clean source tree. Use a fresh output directory for each command.

~~~bash
D=experiments/deepseek-projections/signs
mkdir -p work
bash "$D/check.sh" --sanitizers "$G" work/signs-cpu
bash "$D/check.sh" --hip "$G" work/signs-gpu
~~~

Use `--build-hip` to stop after compilation. The [preparation script](prepare.sh) checks SHA-256 digests and extracts temporary fragments locally. The [harness patch](check_access.patch) applies to a copy of the [common test](../check_moe.hip.cpp). The CPU test checks all 128 sign codes, 65,536 IQ2_XS words and 2,048 packed fields.

Run both synthetic seeds (0 and 104729) on each GPU. Each run covers five format and operation combinations, two to six tokens, six experts per token and six routing patterns. Two edge cases only test correctness. Each GPU handles 1,152 × 5,120 gate/up matrices and 2,560 × 2,304 down matrices.

In `access-*.tsv`, each `time` row lists the format (16, 17 or 18), gate/up (1) or down (0), token count, routing pattern, repetition and six times in microseconds in header order. Each time averages six launches. Across twelve repetitions each variant occupies each position twice.

To compare both GPUs, set `A` and `B` to their output directories. The [summarizer](summarize.cpp) accepts complete, mismatch-free runs and emits a median for every test case.

~~~bash
c++ -std=c++20 -O2 "$D/summarize.cpp" -o work/summarize
work/summarize "$A/access-0.tsv" "$A/access-104729.tsv" \
  "$B/access-0.tsv" "$B/access-104729.tsv" > work/medians.csv
~~~
