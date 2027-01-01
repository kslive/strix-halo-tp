# Read a rank's local expert rows · Gufo C++

**[Home](../../README.md) · [Experiments](../../LAB.md) · [Results](../../RESULTS.md) · [C++ & HIP](../../PATCHES.md)**

[DeepSeek 1214 results](../../models/deepseek-v41-flash/) · [Patch](rows.patch) · [Packing routine](strix_rows.hpp) · [All starts](starts.json)

Each GPU needs a different range of a large expert row. The original loader reads the whole source and discards the peer's part. This change issues an aligned direct read for the local range and packs the result in host scratch space before the device copy. It leaves the GGUFs unchanged.

| Run order | Mode | Draft rank | A upload, s | B upload, s | API ready, s | Read A + B, GB | Decode tok/s |
| --: | :-- | --: | --: | --: | --: | --: | --: |
| 1 | Full | 1 | 43.36 | 122.86 | 129.09 | 395.68 | 46.83 |
| 2 | Sliced | 1 | 23.48 | 54.82 | 61.15 | 204.80 | 46.55 |
| 3 | Sliced | 1 | 23.47 | 68.14 | 74.25 | 204.81 | 48.01 |
| 4 | Full | 0 | 43.28 | 186.31 | 188.52 | 395.68 | 48.59 |

**Time to readiness fell 57.37%** on average (158.80 s → 67.70 s). Total sampled storage reads fell about 48%. The same binary ran all four trials, with 32,768 context, DSpark, no RAM prompt cache and cached weight hashes. The timer includes startup through the local HTTP model check. The first file verification and model downloads are excluded. Bytes come from the two engine processes' last paired Linux `read_bytes` samples, in decimal GB. The upload columns come from each engine's own timer. Hardware and filesystem caches were left intact.

The loader read 46,080 qualifying ranges per rank in each sliced run. Both ranks reported zero fallbacks. Each start passed the seven-output comparison against the same control. That comparison includes a known strict-format failure common to both variants. A one-time placement choice moved the draft to rank 0 in run 4. Between-run variation on B is substantial. The first pair alone, with identical draft placement, improved from 129.09 s to 61.15 s. Treat the 2.35× ratio of means as an observation on this pair, with only two starts per mode. The decode column combines two short 128-token prompts. It moves by less than 1 tok/s inside either pair.

## Scope and fallback

`STRIX_READ_SLICE=1` opts in on each rank. Only direct reads with one local range, no peer range, at least 128 KiB per destination row and no more than half the source width qualify. The helper validates bounds, integer overflow and scratch capacity. If an aligned read or layout check fails before the device copy, the original code rereads and packs the complete block. Device-copy failures propagate.

## Build

Start from the [Linux HIP prerequisites](../../docs/BUILD.md) and a clean output path. The measured executable also includes the [RDMA comparison](../rdma-ready/) with policy 0. Apply both overlays to rebuild the C++ path used by policy 0. The optional Rust flag reader from the historical experiment is no longer built. The engine itself retains Gufo’s upstream dependencies.

~~~bash
cmake -S native -B native/build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build native/build --parallel 4
ctest --test-dir native/build --output-on-failure
bash experiments/deepseek-load/check.sh --sanitizers
bash experiments/rdma-ready/check.sh
native/build/prepare --out work/deepseek gufo-rx4 muse
G=work/deepseek/gufo-rx4
P="$PWD/experiments"
git -C "$G" apply --check "$P/rdma-ready/policy.patch"
git -C "$G" apply "$P/rdma-ready/policy.patch"
cp "$P/rdma-ready/strix_ready.hpp" "$G/src/runtime/distributed/"
git -C "$G" apply --check "$P/deepseek-load/rows.patch"
git -C "$G" apply "$P/deepseek-load/rows.patch"
cp "$P/deepseek-load/strix_rows.hpp" "$G/src/runtime/hip/"
SRC_DIR="$PWD/work/deepseek" BUILD_DIR="$PWD/build/deepseek" bash tools/build.sh gufo-rx4
~~~

For this loader test use the [DeepSeek launch commands](../../models/deepseek-v41-flash/#run-it) on both hosts with `--build "$PWD/build/deepseek"`. Omit the `--ds-*` options. The [current deployment](../deepseek-overlap/) includes additional decoder changes. Select `--read-slice 0` for the original path and `--read-slice 1` for the new path. Look for `STRIX_SLICED` followed by the range count, source bytes, aligned bytes requested and fallback count. A host without compatible direct reads may stay on the original path. Compare actual reads, startup, outputs and memory headroom before adopting the change.
