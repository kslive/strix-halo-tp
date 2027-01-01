# GLM-5.4 · Can a masked value change the answer?

**[Русский](README.ru.md) · [Home](../../README.md) · [Experiments](../../LAB.md) · [Archive](../../ARCHIVE.md) · [Models](../../MODELS.md)**

[Reproduce](#reproduce) · [Full model check](#full-model-check) · [Full API run on two GPUs](#full-api-run-on-two-gpus)

**Archived configuration.** See the [earlier measurements and limits](../../ARCHIVE.md).

[GLM-5.4](../../models/glm54-pair/) · [Shader patch](mask.patch) · [Measurements](checks.json)

On a Radeon 8060S with RADV, changing values in masked cache rows sometimes changes the attention output. Even flipping the sign of a zero scale is enough. Here is a standalone test using GGML. No model weights or network connection are needed for the computation.

The input uses 32 query heads, one shared K/V head, 576 K features and 512 V features. A Q8_0 row contains 18 blocks. V shares the first 16. The mask uses F16, with F32 accumulation and cooperative matrices enabled. The kernels run on one GPU. The two suites use 36 and 128 starting tensors. For each, the test changes masked values five ways, changes one visible row, and restores the original data.

| Sweep | Masked probes | Baseline changes | Patched changes | Visible changes on each | Matching resets on each | Original output SHA-256 |
|---|---:|---:|---:|---:|---:|---|
| Causal | 180 | 60 | 0 | 36/36 | 36/36 | Match |
| Extended | 640 | 383 | 0 | 128/128 | 128/128 | Match |

**Scope.** This is an optional stability experiment. The two GGML sweeps do not measure decode speed or model quality. [Upstream issue 26744](https://github.com/ggml-org/llama.cpp/issues/26744) describes a related observation. These measurements apply to the shapes and backend tested here.

The shader looks at the final real query first. If that entry masks the column with negative infinity, it checks the preceding queries in reverse order. Only an entirely masked column gets explicit positive zeros before the matrix multiply. Finite negative values are kept. Sparse attention, indexed biases, other head dimensions, other K/V types and the full shared-memory staging path are unchanged. Extra reads can cost time, especially with long masks.

## Reproduce

Follow the [build prerequisites](../../models/glm54-pair/) first. Use a fresh GPU source tree and two different build directories. Run on an idle GPU. Keep the output directory private. The test refuses to overwrite a tensor file.

```bash
set -eu
umask 077
area="$PWD/experiments/hidden-kv"
run="$(mktemp -d)"
native/build/prepare llama-glm-gpu
src="$PWD/work/llama-glm-gpu"
for variant in before after; do
    if [ "$variant" = after ]; then
        git -C "$src" apply --check --whitespace=error "$area/mask.patch"
        git -C "$src" apply --whitespace=error "$area/mask.patch"
    fi
    BUILD_DIR="$run/$variant" bash tools/build.sh llama-glm-gpu
    lib="$run/$variant/llama-glm-gpu/bin"
    for suite in basic extended; do
        c++ -std=c++17 -O3 -Wall -Wextra -Wpedantic -Werror \
          -isystem "$src/ggml/include" "$area/$suite/matrix.cpp" \
          -o "$run/driver" -L"$lib" -Wl,-rpath-link,"$lib" \
          -l:libggml-vulkan.so -l:libggml-base.so.1 -l:libggml.so.1 -pthread
        out="$run/$suite-$variant"
        LD_LIBRARY_PATH="$lib${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}" GGML_VK_VISIBLE_DEVICES=0 \
          "$run/driver" active "$out.bin" >"$out.txt"
        awk '$1=="row" && $6>0 && $6<6 {all++;changed+=($7!=0)}
             END{print changed+0,"of",all,"masked cases changed"}' "$out.txt"
    done
done
cmp "$run/basic-before.bin" "$run/basic-after.bin"
cmp "$run/extended-before.bin" "$run/extended-after.bin"
c++ -std=c++17 -O2 "$area/check_gate.cpp" -o "$run/check-gate"
"$run/check-gate"
cmake --build native/build --target check_columns
native/build/check_columns
```

Compare the counts and the two pairs of binary outputs on your own GPU. Absolute bits can vary between devices. The final C++ check validates the published data and rejects 46 deliberately damaged samples. Each result row lists query length, occupied rows, capacity, seed, variant, differing bit patterns, differing values, differences in the first and last query, and peak absolute difference. The stored SHA-256 covers the concatenated original output tensors in each sweep.

## Full model check

On two GPUs, the original shader gave **0/4** exact repeats. With the patch the result was **4/4**. Each build started a fresh GLM-5.4 LoopAware IQ2 process with Q8_0 KV, context 32,768 and DFlash2 at depth 3. After warm-up we sent four temperature-zero requests and repeated them in reverse order. Each answer had 320 tokens and zero tokens served from the prompt cache. Seven additional checks scored 6/7 on both builds. All eight long answers changed across builds. Reproducibility within one run and agreement with the old output are different properties.

[Per-pair results](pairs.json) include hashes, one-based positions of the first differences and comparisons of inputs to the collective on each GPU. A zero position denotes no difference in the observed range. For each pair we checked 13,568 buffers per GPU before summation (64 steps, 212 reductions per step). No differences were observed in the 108,544 comparisons with the patch. Internal diagnostics are separate from the public command below, which checks the API response hashes.

| Task | First different token before | After |
|---|---:|---:|
| py_cache | 87 | — |
| en_sky | 49 | — |
| ts_queue | 9 | — |
| ru_rail | 39 | — |

Run once per build with a fresh server, the same weights and no other requests. The GPU patch must be active on both machines. The example uses a server already listening on a local port. An early stop, nonzero prompt reuse or missing cache counters invalidate the comparison. This small sample does not establish a general quality or speed improvement.

```bash
cmake --build native/build --target bench check_columns
native/build/check_columns
dest="$(mktemp -d)"
native/build/bench --model glm54-pair --family glm --port 8080 \
  --suite glm54-repeat --out "$dest/repeats.jsonl"
```

## Full API run on two GPUs

We repeated the one-client [model benchmark](../../models/glm54-pair/). The server used LoopAware IQ2, DFlash2 at width 3, sampled edits, 2,048-token microbatches, a 32,768-token window and Q8_0 KV. We changed only the Vulkan library on both GPUs. We ran each build once on a fresh server with extra diagnostics disabled. All 144 measured requests reported zero reused input tokens.

| GPU library | Matching repeats | Decode, tok/s | With input, tok/s | First token, s | Checks |
|---|---:|---:|---:|---:|---:|
| Standard | 0/10 | 10.310 | 9.498 | 2.758 | 39/52 |
| Patched | 10/10 | 10.450 | 9.633 | 2.752 | 40/52 |

Each run includes ten prompts and their reverse order, 320 tokens per answer at temperature zero. Repeats compare hashes **within** a build. Across builds 0/20 long answers matched. Rates and latency are medians. Decode divides 319 by the first-to-last interval. The next column divides 320 by time from request to last token. The 52 grades come from separate requests. Identical repeats alone do not establish correctness. The timing difference includes the effects of generating different text.

Changes on graded requests

- `think_spot_05` · fail → pass

Use the [original measurements](../../models/glm54-pair/measurements.json), the [new run](stability.json) and the [C++ comparison](../../native/tests/check_stable_api.cpp). Start the model with the same API profile for each build. Use a fresh output directory for each run.

~~~bash
cmake --build native/build --target bench check_stable_api
native/build/check_stable_api
dest="$(mktemp -d)"
native/build/bench --model glm54-pair --family glm --port 8080 --suite api --out "$dest/api.jsonl"
~~~
