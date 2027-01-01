# IQ3_S expert projections on Radeon 8060S

**[Home](../../README.md) · [Experiments](../../LAB.md) · [Archive](../../ARCHIVE.md) · [Models](../../MODELS.md)**

**Archived configuration.** See the [earlier measurements and limits](../../ARCHIVE.md).

[397B results](../../models/qwen35-397b-a17b/) · [Microbenchmark](micro.cpp) · [532 timing rows](timings.csv)

**Result.** Keep the reference kernel. The most competitive alternatives were within a microsecond of their control. Combining the sign operations into packed integer code produced longer execution times here.

The test covers a single GPU’s half of the 397B gate and up projections. It uses synthetic IQ3_S blocks with 4,096 inputs, 512 rows per expert, 512 experts and 10 selections per token. This is a hardware-specific microbenchmark. Its units are **microseconds per graph**. None of the numbers below are full-model token rates.

## Results

The two series each include their own unmodified reference. Each entry is the arithmetic mean of per-case median times. Smaller is better.

| Series | Variant | Mean of medians, µs | Change |
| :-- | :-- | --: | :-- |
| 1 | Reference | 107.16 | Unmodified IQ3_S projection kernel |
| 1 | [A](a.patch) | 123.89 | Expand four sign bits into byte lanes, keeping FMA order |
| 1 | [C](c.patch) | 127.98 | A plus direct reads from the IQ3_S table |
| 1 | [D](d.patch) | 123.16 | A plus two packed loads of sign bytes |
| 2 | Reference | 107.51 | Same kernel as the reference in series 1 |
| 2 | [E](e.patch) | 109.02 | Direct lookup without the shared table copy |
| 2 | [F](f.patch) | 108.01 | Packed sign loads, original arithmetic |
| 2 | [G](g.patch) | 123.27 | Apply signs with XOR on floating-point bit patterns |
| 2 | [H](h.patch) | 108.29 | Read a tile of activations before entering the row loop |

Seven variants matched the reference bit for bit across **1,290,240 output values** each. The check covers one to eight positions and seven routing layouts including repeated and masked IDs. An earlier direct-lookup implementation failed the very first comparison because the lookup offset was added before the index was complete. C corrects the indexing. The failed version was excluded.

For timings, 2, 3, 4 and 7 positions each use all seven layouts. Each case takes seven warm-ups and 100 measured graph submissions. `p15_us`, `median_us` and `p85_us` are elements 15, 50 and 85 in the zero-indexed sorted samples. The test synchronizes and compares the output after each submission, outside the measured interval. The station was also checking weights on its SSD. These runs are useful for rejecting slower candidates. Separate isolated runs would be needed to distinguish small effects.

## Reproduce

Use the [Qwen Vulkan build](../../docs/BUILD.md) and a second fresh tree for a candidate. Apply **one** diff at a time. These changes target the runtime shader sources for a codegen-enabled Vulkan backend. Confirm `codegen: on` in the startup log.

```bash
# From the repository root with work/llama-qwen and build/llama-qwen already present
set -eu
candidate=f
native/build/prepare --out work/iq3 llama-qwen
git -C work/iq3/llama-qwen apply "$PWD/experiments/iq3-s/$candidate.patch"
SRC_DIR="$PWD/work/iq3" BUILD_DIR="$PWD/build/iq3" bash tools/build.sh llama-qwen

base="$PWD/build/llama-qwen/bin"
testlib="$PWD/build/iq3/llama-qwen/bin"
g="$PWD/work/llama-qwen/ggml"
c++ -O3 -std=c++17 -UNDEBUG -I"$g/include" -I"$g/src" experiments/iq3-s/micro.cpp \
  -L"$base" -lggml-vulkan -lggml-base -lggml -o build/iq3-probe
LD_LIBRARY_PATH="$base" build/iq3-probe save build/reference.bin
LD_LIBRARY_PATH="$testlib" build/iq3-probe check build/reference.bin
LD_LIBRARY_PATH="$base" build/iq3-probe timing build/reference.bin
LD_LIBRARY_PATH="$testlib" build/iq3-probe timing build/reference.bin
```

The save command requires a new file. Use the same host, driver and compiler for the reference and the candidate. A mismatch fails the run. The file is local and contains synthetic floating-point outputs only.

To recompute the table from the committed CSV, run `native/build/report iq3-s`.
