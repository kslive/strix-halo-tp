# GLM 5.4 · cache join on the GPU

**[Русский](README.ru.md) · [Home](../../README.md) · [Experiments](../../LAB.md) · [Archive](../../ARCHIVE.md) · [Models](../../MODELS.md)**

**Archived configuration.** See the [earlier measurements and limits](../../ARCHIVE.md).

In the second pass, the patch copies just the local window and restores the original storage. At **8,192 Q8 rows** this operation ran **2.47–4.16×** faster. At 256 rows the original path won. These ratios cover one operation and cannot predict whole-model tok/s.

<a href="samples.json">
  <picture>
    <source media="(max-width: 600px)" srcset="../../assets/loop-history-small-v9aae25b99bd9.svg">
    <img alt="Q8 cache join time ratio per GPU for 256 to 262144 history rows." src="../../assets/loop-history-ve99b16838c0e.svg">
  </picture>
</a>

## What changes

In a repeated GLM layer, one softmax sees two sets of keys. The first pass has a growing prefix. The second pass has a local window. The same position can contribute twice with distinct data. Dropping overlapping positions would change the computation.

The original graph concatenates both banks. [The patch](window.patch) saves a window-sized slice of unused space after the padded high-water mark, copies in the local window and builds a view over the combined rows. After the attention consumer runs, a third short copy puts the saved bytes back. A later cache expansion or rewind sees the original contents.

The fast path needs a unified single sequence, flash attention, contiguous compatible banks with 576 columns and enough spare space. The window must contain 256 to 1,024 rows, in multiples of 256. The prefix must be at least three windows for F16 and Q8_0 or eight for Q4_0. The fallback uses the original concatenation. The measurements below use a 256-row window. Larger windows are covered by the layout tests only.

## Measurements

Each cell gives the minimum and maximum of four ratios, two runs on each of two Radeon 8060S GPUs. Each ratio divides the median time for a full join by the median time for the short copies. We measured the GPUs separately through the RPC backend. We include the dependent read and restoration. We exclude attention, weight loading and token generation. These are measurements of the cache format, independent of weight quantization.

**Bold** means all four series improved in both orders and each won at least 9 of 12 pairs. The chart uses a logarithmic scale. A ratio below 1 means the patch took longer.

<!-- history-table -->
| History rows | Q8_0 | F16 | Q4_0 |
| --: | --: | --: | --: |
| 256 | 0.86–0.94× | 0.96–1.14× | 0.86–0.99× |
| 512 | 0.99–1.14× | **1.07–1.34×** | 0.93–1.08× |
| 768 | **1.11–1.31×** | **1.16–1.56×** | 0.98–1.14× |
| 1024 | **1.18–1.43×** | **1.18–1.74×** | 1.01–1.21× |
| 2048 | **1.57–1.85×** | **1.63–1.92×** | **1.27–1.48×** |
| 4096 | **2.09–2.20×** | **2.38–2.95×** | **1.46–1.98×** |
| 8192 | **2.47–4.16×** | **3.90–5.11×** | **1.78–2.47×** |
| 16384 | **4.15–5.77×** | **6.20–10.02×** | **2.62–3.75×** |
| 32768 | **4.92–6.95×** | **6.96–11.64×** | **3.26–4.50×** |
| 65536 | **8.71–13.25×** | **13.70–18.72×** | **5.01–8.07×** |
| 131072 | **10.36–14.83×** | **16.85–22.93×** | **6.73–8.27×** |
| 262144 | **18.58–27.68×** | **20.76–37.42×** | **11.25–14.81×** |
<!-- /history-table -->

[Raw samples](samples.json) store the run number, device index, format, history rows, window rows, joins per graph and the two arrays of twelve timings in microseconds per join. Even indices starting at zero run the full join first, odd indices run the patch first. Each graph contains 8 joins below 32,768 rows, 4 up to 65,536 and 2 beyond. Each timed graph changes one byte of the input and waits for that byte in the output. This avoids measuring only RPC submission.

## Correctness and limits

[The layout test](window-test.cpp) checks 300 layouts, 4,200 rejected inputs, 480 executions and 2,386,132,992 bytes. It compares both the joined output and the original storage after the consumer runs. Graphs with an insufficient tail keep the fallback.

On a reduced GLM fixture with tensor parallelism and four rewinds, two candidate builds also included mask reuse. One additionally skipped redundant index ranking when every row was eligible. All 3,086,592 output values matched between each build with changes disabled and enabled on the same pair of GPUs. F16 and Q8_0 passed the separate CPU comparison. **Q4_0 failed that comparison even with the optimization disabled**. The error was 0.000722 against a 0.0001 limit. We kept the limit and selected Q8_0 for model tests. This diagnostic uses a smaller network and does not validate the full weights.

## Reproduce

From this repository root, use a fresh directory, a C++20 compiler, CMake and Ninja. The patch also applies on its own to the pinned upstream tree. The following CPU check needs no model files.

```sh
set -eu
here="$PWD/experiments/loop-history"
src="$PWD/llama-history"
build="$PWD/history-build"
git init -q "$src"
git -C "$src" fetch --depth 1 https://github.com/ggml-org/llama.cpp.git 29bf7a1b237341063bd14b40b3b372eeec218c2c
git -C "$src" checkout --detach FETCH_HEAD
git -C "$src" apply --check "$here/window.patch"
git -C "$src" apply "$here/window.patch"
cmake -S "$src" -B "$build" -G Ninja -DCMAKE_BUILD_TYPE=Release \
  -DBUILD_SHARED_LIBS=ON -DGGML_NATIVE=OFF -DGGML_METAL=OFF -DGGML_OPENMP=OFF \
  -DGGML_ACCELERATE=OFF -DGGML_BLAS=OFF -DGGML_RPC=ON \
  -DLLAMA_BUILD_COMMON=ON -DLLAMA_BUILD_TESTS=ON -DLLAMA_BUILD_TOOLS=OFF \
  -DLLAMA_BUILD_APP=OFF -DLLAMA_BUILD_EXAMPLES=OFF -DLLAMA_BUILD_SERVER=OFF
cmake --build "$build" --target test-llama-archs test-kv-cache -j 4
"$build/bin/test-kv-cache"
for target in window-test bench; do
  c++ -std=c++20 -O2 -I"$src/ggml/include" -I"$src/src/models" "$here/$target.cpp" \
    -L"$build/bin" -Wl,-rpath,"$build/bin" -lggml -lggml-cpu -lggml-base -o "$build/$target"
done
"$build/window-test"
"$build/bench" --cpu
```

For a local Vulkan build enable `-DGGML_VULKAN=ON` at configuration and run `"$build/bench" --device Vulkan0`. With an existing trusted RPC setup, pass one or more endpoints to `--rpc`. Each endpoint selects its first device. The CPU sweep stops at 8,192 rows. The GPU sweep goes to 262,144 and allocates about 1 GiB at peak for the largest F16 case. [The benchmark](window-bench.hpp) deliberately exercises both paths even below the switching threshold.

For an inference build use `STRIX_LOOP_TAIL=1` in the environment of the process that builds the graph. The default is off. The microbenchmark always measures both variants. Run `native/build/pages --check` from the repository root to verify the published table and charts.
