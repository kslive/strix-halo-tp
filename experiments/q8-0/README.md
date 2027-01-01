# Q8_0 dense projections on the Radeon 8060S

**[Home](../../README.md) · [Experiments](../../LAB.md) · [Archive](../../ARCHIVE.md) · [Models](../../MODELS.md)**

**Archived configuration.** See the [earlier measurements and limits](../../ARCHIVE.md).

[Qwen3.5 397B](../../models/qwen35-397b-a17b/) · [1,320 measurements](timings.csv) · [Recompute](../../native/src/csv.cpp)

**Keep the stock kernel.** A loop unrolled twice looked promising on a single buffer. Its 6.50% reduction in microbenchmark time fell to 0.60% in the larger test. In four of the seven rounds the change made the run slower. We left the recommended build unchanged.

## Measurements

Each entry sums the median times of **20 matrix shapes** in microseconds. Lower is faster. Compare variants within a column. The twelve-buffer graph amortizes submission across twelve operations, so its per-operation score has a different baseline. These measurements cover a dense projection on one GPU. They cannot be interpreted as a change in full-model tokens per second.

| Shader | One buffer | Twelve buffers | Change on twelve | Modification |
|:--|--:|--:|--:|:--|
| Reference | 2633.8 | 1809.3 | — | Original Q8_0 kernel |
| [A](a.patch) | 2549.5 | 1829.2 | +1.10% | Reuse a loaded weight tile across columns |
| [B](b.patch) | 2462.7 | 1798.5 | −0.60% | Process two tiles per loop |
| [C](c.patch) | 2664.3 | 1849.5 | +2.22% | Process eight tiles before the smaller loops |
| [D](d.patch) | 2624.5 | 1822.2 | +0.71% | A plus B |
| [E](e.patch) | 2673.1 | 1841.6 | +1.79% | A plus C |
| [F](f.patch) | 2695.6 | 1814.5 | +0.29% | Explicit Q8_0 lane indexing and packed loads |

The [first fixture](fixture.cpp) runs the reference five times and each variant twice. The [second](bank.cpp) reads the same synthetic weights from twelve distinct buffers in a single graph. We rotated the order of the seven builds across seven rounds. B ranged from **1.29% faster to 1.72% slower** than the reference by elapsed time within each round.

Both fixtures generate identical inputs with a fixed seed. We checked all five matrix dimensions at batch widths 1 through 8 against 847,872 floats saved using the unmodified library. Only widths 2, 3, 4 and 7 contribute timing data. Every bank run checks every buffer on the first iteration and on the last timed iteration. Across seven checks and 49 timed runs, **791,347,200 float comparisons** matched bit for bit. These include repeated comparisons against the same reference values.

## Reproduce one variant

Start with the [Qwen Vulkan build](../../docs/BUILD.md) and a fresh second tree. Apply a single patch. Build both libraries with the same compiler and run on the same host. The fixture refuses to overwrite a saved reference.

```bash
set -eu
candidate=b
native/build/prepare --out work/q8 llama-qwen
git -C work/q8/llama-qwen apply "$PWD/experiments/q8-0/$candidate.patch"
SRC_DIR="$PWD/work/q8" BUILD_DIR="$PWD/build/q8" bash tools/build.sh llama-qwen

base="$PWD/build/llama-qwen/bin"
testlib="$PWD/build/q8/llama-qwen/bin"
g="$PWD/work/llama-qwen/ggml"
for tool in fixture bank
do
  c++ -O3 -std=c++17 -UNDEBUG -I"$g/include" -I"$g/src" "experiments/q8-0/$tool.cpp" \
    -L"$base" -lggml-vulkan -lggml-base -lggml -o "build/q8-$tool"
done
export GGML_VK_VISIBLE_DEVICES=0
ref=build/q8-reference.bin
LD_LIBRARY_PATH="$base" build/q8-fixture save "$ref"
for lib in "$base" "$testlib"
do
  LD_LIBRARY_PATH="$lib" build/q8-bank check "$ref"
  LD_LIBRARY_PATH="$lib" build/q8-bank timing "$ref"
done
native/build/report q8-0
```

The report reads the committed CSV. A local timing run prints input dimension, output dimension, width and three order statistics to the terminal. The fixtures store low, median and high times from samples 16, 51 and 86 of 100 (upper median) for a single buffer and samples 4, 13, 22 of 25 for twelve buffers after sorting. All times exclude warm-up iterations.
