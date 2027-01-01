# GLM-5.3 Flash · tuning the dense Q6_K layers

**[Home](../../README.md) · [Experiments](../../LAB.md) · [Results](../../RESULTS.md) · [C++ & HIP](../../PATCHES.md)**

<details>
<summary>On this page</summary>

- [One stream on two machines](#one-stream-on-two-machines)
- [Two-machine cost](#two-machine-cost)
- [Which projections actually switched?](#which-projections-actually-switched)
- [Why Q6_K on an IQ2_XXS model?](#why-q6_k-on-an-iq2_xxs-model)
- [Numerical checks on gfx1151](#numerical-checks-on-gfx1151)
- [Reproduce](#reproduce)

</details>

[Model and baseline](../../models/glm53-flash/) · [Engine diff](rows.patch) · [Single-kernel timings](kernels.json) · [Paired runs](runs.json) · [Report](../../native/src/trials.cpp)

**34.28 → 34.68 tok/s on one stream (+1.14%).** The automatic selector won 38 of 40 requests across the two matched rounds. All 100 timed responses after the first control matched it exactly. The median time saving in the isolated kernel was 9.12%.

## One stream on two machines

| Mode | Round | Median | Pooled | Code | Prose | Peak | First token, ms | Wins |
| ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| 0 | 1 | 34.47 | **34.25** | 41.79 | 30.58 | 47.68 | 665.7 | — |
| 1 | 1 | 34.59 | **34.67** | 42.19 | 30.99 | 48.15 | 652.8 | 18/20 |
| 2 | 1 | 34.80 | **34.55** | 41.97 | 30.90 | 47.65 | 662.9 | 17/20 |
| 3 | 1 | 34.28 | **34.28** | 41.84 | 30.59 | 47.84 | 661.5 | 11/20 |
| 1 | 2 | 34.91 | **34.68** | 42.30 | 30.96 | 47.56 | 664.0 | 20/20 |
| 0 | 2 | 34.38 | **34.32** | 41.89 | 30.62 | 47.54 | 659.2 | — |

All rates are output tokens per second. Each run uses the [same ten prompts](../../bench/prompts.json), forward then reverse, with 320 generated tokens each. Four prompts are code. Six are English or Russian prose. Pooled throughput divides 6,380 inter-token intervals by the sum of first-to-last-token times. First-token latency is a median. Wins compare the same prompt and position to mode 0 **in the same round**.

We ran the full control first, then the full selector. The next two runs tested each kernel separately. In the repeat we ran the full selector first and the full control last. Pooled throughput rose by **+1.22%** in the first round and **+1.06%** in the repeat. Summing times across rounds gives 10/10 prompt wins. Removing each prompt in turn gives a range of **+1.09% to +1.20%**. The first round with only the one-row implementation gained 0.85%. Isolating the two-row implementation gave +0.07%, which changes sign when one prompt is removed.

| Mode | Round | Smoke | Direct | Thinking | Visible matches to first control |
| ---: | ---: | ---: | ---: | ---: | ---: |
| 0 | 1 | 2/4 | 11/24 | 21/24 | 75/75 |
| 1 | 1 | 2/4 | 11/24 | 21/24 | 75/75 |
| 1 | 2 | 2/4 | 11/24 | 21/24 | 75/75 |
| 0 | 2 | 2/4 | 11/24 | 21/24 | 75/75 |

The full runs include 52 graded checks and three warm-ups. Matching covers visible text, tool names and arguments, including warm-ups. The benchmark records only a length for any separate reasoning field. The public [runs.json](runs.json) contains match flags. Text and hashes stay out of the repository. The shorter runs skip smoke and quality, which can affect the initial state of the adaptive draft selector.

The [comparison code](../../native/src/paired.cpp) reports both request wins and wins by prompt, adding forward and reverse times before comparing each pair. The sensitivity range repeats the comparison ten times, leaving out a different prompt and its reverse each time. This measures how much the result depends on one prompt. It does not estimate the error on unseen prompts.

## Two-machine cost

| Mode | Round | A, W | B, W | Pair, J/token | A, GiB | B, GiB | RX lost |
| ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| 0 | 1 | 125.4 | 110.3 | 7.345 | 162.99 | 163.14 | 0 |
| 1 | 1 | 122.3 | 110.1 | 7.160 | 162.90 | 163.00 | 0 |
| 2 | 1 | 125.8 | 110.3 | 7.302 | 163.11 | 163.07 | 0 |
| 3 | 1 | 125.5 | 109.9 | 7.333 | 162.95 | 163.10 | 0 |
| 1 | 2 | 125.3 | 110.3 | 7.257 | 162.95 | 162.88 | 0 |
| 0 | 2 | 125.0 | 110.3 | 7.320 | 163.00 | 162.89 | 0 |

These estimates use the APU power sensors during 20 requests, including time to first token. They exclude loading and warm-up. Each RDMA column includes both directions on that system. The counters cover the same transfers as seen from each end. [Sampling method, temperatures and limitations](../../bench/SENSORS.md)

## Which projections actually switched?

The selector supports seven layouts. **Five** produced a first-use marker on both ranks. Mode 2 covered input width × output rows of 2,048 × 4,096, 4,096 × 4,096 and 4,096 × 6,144. Mode 3 covered 4,096 × 2,048 and 8,192 × 2,048. Mode 1 used all five. Each marker records the first batch for one layout. Markers do not count later calls. The other two layouts were measured only in isolation.

The counters span **17,550 speculative steps** in six speed suites, including their warm-ups. Each run used 2,925 steps. In the first pair, total target verification time fell from 157.95 to 155.65 seconds. Drafting took 23.44 and 23.46 seconds. The rest of the response still involves the draft, routed experts, memory traffic and transfers between machines.

![GLM Q6_K kernel savings by input width, output rows, token batch and number of weight buffers](../../assets/glm-q6.svg)

## Why Q6_K on an IQ2_XXS model?

The GGUF stores different tensor types. The routed experts use very low precision, while much of the dense path uses Q6_K. In the last 50,000 launches of an earlier GLM trace, 7,236 calls to the standard Q6_K vector kernel accounted for **33.04%** of summed kernel time. This fraction excludes much of model loading and can include overlapping GPU work. It motivates the test without predicting a wall-clock gain.

The [patch](rows.patch) keeps the packed Q6_K weights, Q8_1 inputs, dot product and 32-lane reduction. It varies the number of waves in a block and reuses activation data across rows. The batched vector code lives in the shared DS4 kernels in the pinned Laguna tree. This experiment is scoped to the GLM-5.3 Flash launcher.

| Mode | Computation |
| ---: | --- |
| 0 | Existing adaptive GLM profile, new Q6_K dispatch disabled |
| 1 | Use both selected kernels according to the shape |
| 2 | Only the one-row kernel on its assigned shapes |
| 3 | Only the two-row kernel on its assigned shapes |

For two, three, four or six tokens, a 2,048-row projection and the 12,288-wide down projection use the two-row kernel. The other tested projections use one row per wave and an unroll factor of two. Both kernels use four waves per block. The dispatcher checks the GPU architecture, tensor type, dimensions, layout and strides. It falls back to the existing code for all other cases, including fused or routed calls.

## Numerical checks on gfx1151

The initial unroll-by-four variant changed **335,090** values in the first test. We dropped it before any model run. The published component 4 uses two rows per wave with the original iteration order. The six retained components were tested on the same tensors as the reference. Each test checks the complete output buffer, finite values and guard regions.

| Component | Rows / wave | Waves / block | Unroll |
| ---: | ---: | ---: | ---: |
| 1 | 1 | 1 | 1 |
| 2 | 1 | 4 | 1 |
| 3 | 1 | 4 | 2 |
| 4 | 2 | 4 | 1 |
| 5 | 2 | 1 | 1 |
| 6 | 2 | 2 | 1 |

The component sweep checked **2,764,800** output values per pass. We ran it twice for selection, then once with the public test harness. A separate test of the automatic dispatcher covered **1,382,400** values including fallbacks. All of these comparisons were bitwise exact. These checks cover one compiler and GPU target. Different optimization and contraction settings can change this result.

Four token counts and eight buffer configurations give 32 measurements. One shape has both repeated and rotating weights. We rotated the launch order, warmed each mode with one call per weight buffer and timed 12 launches with HIP events. The component table uses medians of 15 rounds. The final selector table uses medians of nine. Mode 1 reduced the measured kernel time by **1.42–26.13%**, with a median reduction of **9.12%** across the 32 cases. The matrix layouts occur with very different frequencies during generation.

[kernels.json](kernels.json) gives the dimensions, weight-buffer count and timings in microseconds. The component columns start with the reference, then 1–6. The selector columns follow deployment modes 0–3. The trace summary includes the call count and time in nanoseconds, Q6_K calls and percentage, then grouped counts, median microseconds and total milliseconds. The rejected rows give the shape, initial component ID and mismatch count.

## Reproduce

Use the [build environment](../../docs/BUILD.md) and [GLM weights](../../models/glm53-flash/weights.json) on each host. Start with a separate prepared source tree and no other experimental patch. Build Gufo before Laguna. The check script reads the HIP compiler command from that Ninja build. Run the tests on an idle gfx1151. Omit `--run` to compile only.

~~~bash
native/build/prepare --out work/glm-q6 gufo muse laguna
git -C work/glm-q6/laguna apply --check "$PWD/experiments/glm-q6/rows.patch"
git -C work/glm-q6/laguna apply "$PWD/experiments/glm-q6/rows.patch"
# Include this optional link change for round 2.
git -C work/glm-q6/laguna apply "$PWD/experiments/glm-q6/portable.patch"
for engine in gufo laguna; do
    SRC_DIR="$PWD/work/glm-q6" BUILD_DIR="$PWD/build/glm-q6" \
      bash tools/build.sh "$engine" -DCMAKE_LINK_DEPENDS_USE_LINKER=OFF
done
export HIP_PATH="${ROCM_PATH:-/opt/rocm}"
export LD_LIBRARY_PATH="${ROCM_PATH:-/opt/rocm}/lib${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}"
build=(--source work/glm-q6/laguna --build build/glm-q6/laguna)
native/build/report glm-q6 check "${build[@]}" --sweep --run
native/build/report glm-q6 check "${build[@]}" --run
~~~

For the repeat we relinked the same object files with the build-tree search path removed. The optional [linker patch](portable.patch) scopes this change to Gufo. We prepared the pinned CMake tree again with both diffs and relinked the existing object files using the resulting Ninja link command. The executable matched the file used in round 2 byte for byte. This check covers the link step only. Verify dependencies before launching. The launcher supplies the binary directory, build directory and ROCm libraries with `LD_LIBRARY_PATH`. Set `--rocm` to the runtime prefix on each machine if necessary. The transport library, JPEG and WebP libraries must resolve on both ranks.

~~~bash
exe=build/glm-q6/laguna/gufo
readelf -d "$exe" | grep -E 'NEEDED|RPATH|RUNPATH'
LD_LIBRARY_PATH="$PWD/build/glm-q6/laguna:$PWD/build/glm-q6:${ROCM_PATH:-/opt/rocm}/lib" ldd -r "$exe"
~~~

Set up the two control sockets and RDMA link following [the GLM launch guide](../../docs/RUN.md#2b-glm-53-flash). The tests used an authenticated private tunnel for setup. Choose the same mode on both hosts. Start A, establish the forwards, then start B. For each new mode stop both ranks and use fresh sockets. The launcher sets `STRIX_GLM_Q6_ROWS` and uses loopback port 19561. Check for `STRIX_GLM_Q6_LAYOUT` on both ranks in enabled modes.

~~~bash
export MODE=1
args=(--root "$ROOT" --rail "$RAIL" --build "$PWD/build/glm-q6" --experimental-glm-q6 "$MODE")
# A
native/build/launch glm53-flash rank0 "${args[@]}" --run
# B
native/build/launch glm53-flash rank1 "${args[@]}" --run
~~~

On A, choose just `speed` for a speed-only run. The last two commands read the published measurements on any host.

~~~bash
OUT=$(mktemp -d "$ROOT/glm-q6-${MODE}.XXXXXX")
for SUITE in smoke speed quality; do
  native/build/bench --model glm53-flash --family glm --port 19561 \
    --suite "$SUITE" --out "$OUT/$SUITE.jsonl"
done
native/build/report glm-q6 kernels
native/build/report glm-q6
~~~
