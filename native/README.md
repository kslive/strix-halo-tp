# Native tools

**[Home](../README.md) · [Setup](../docs/README.md) · [Models](../MODELS.md) · [C++ & HIP](../PATCHES.md) · [Experiments](../LAB.md)**

[Build the engines](../docs/BUILD.md) · [DeepSeek 1214](../models/deepseek-v41-flash/) · [Qwen4 RDMA test](../experiments/rdma-ready/)

From the repository root, build with CMake 3.20+, a C++20 compiler, libcurl, OpenSSL and nlohmann/json. See [the build guide](../docs/BUILD.md#build-the-local-tools) for include paths. The tools read manifests from this checkout. Set `STRIX_ROOT` when running a copied binary from another checkout.

~~~bash
cmake -S native -B native/build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build native/build --parallel 4
ctest --test-dir native/build --output-on-failure
BIN=$PWD/native/build
"$BIN/scores"
~~~

| Program | Use |
| :-- | :-- |
| [`station-router`](router/) | Optional loopback API with a FIFO queue, model readiness checks and streaming. Build with `-DSTRIX_ROUTER=ON`. |
| [`serving`](src/serving.cpp) | Recompute the [post-deployment results](../experiments/serving/) for all eight models. Use `--ru` for the Russian tables. |
| [`routes`](cli/routes.cpp) | Compare two endpoints on one resident engine or [check the saved measurements](#compare-two-routers). |
| `pages` | Check both front pages, active and archived results, engine digests and speed charts. Use `--write` to rebuild from measured streams. |
| [`readers`](src/readers.cpp) | Recompute the [Qwen4 long-answer comparison](../experiments/gufo-cover/long/). Use `--ru` for the Russian table. Run `bench --suite long-forward` and `bench --suite long-reverse` with Qwen to repeat each order. |
| [`bench`](src/bench.cpp) | Run paired, smoke, budget or quality suites with the [fixed prompts](../bench/prompts.json) and [24 checks](../bench/fixed24.json). See [DeepSeek sampling](../experiments/deepseek-overlap/SAMPLING.md) for seed, temperature and the 72 edge probes. Use `--plan` to print the public request bodies without contacting a server. |
| [`events`](events/) | Copy an SSE stream to stdout unchanged and record output and timing flags on stderr. |
| `measure` | Time an OpenAI-compatible stream on loopback and validate token counts and optional answer checks. |
| [`streams`](cli/streams.cpp) | Validate [recorded reader comparisons](../experiments/stream-languages/), test fragmented events or compare two readers against an idle local endpoint. |
| [`report`](cli/report.cpp) | Recompute 15 groups of experiments, validate recorded HIP sweeps and check GGUF tensor inventories. |
| `scores` | Recompute the DeepSeek pilot and both 20-request series, plus eleven Qwen4 RDMA runs. Checks request ordering, timing and lengths. No GPU or model files needed. |
| `weights` | Print download commands, locate runtime inputs or verify the pinned contents of all model files. |
| `prepare` | Fetch the pinned engine commits and verify and apply the patch layers. Accepts an optional local Git mirror with one directory per engine. |
| [`derive`](src/derive.cpp) | Build DBlaze, Flash Next Q2, MiniMax or standalone 397B inputs from [pinned source files](../docs/WEIGHTS.md). |
| [`launch`](src/launch.cpp) | Preview or run any of the 22 model roles, including [GLM channel setup](src/channels.cpp) and [opt-in experiments](src/launch.cpp). |
| `pair` | Preview or start either rank for [DeepSeek transfers and sampling](../experiments/deepseek-overlap/) or Qwen4 RDMA. |

~~~bash
"$BIN/weights" plan deepseek-v41-flash "$ROOT"
"$BIN/weights" paths deepseek-v41-flash "$ROOT"
"$BIN/weights" verify deepseek-v41-flash "$ROOT"
"$BIN/prepare" --out work/example gufo-rx4 muse
"$BIN/pair" deepseek-v41-flash rank0 --root "$ROOT" --rail "$RAIL" --context 1048576 --build "$PWD/build/ds-combined" --ds-width 2 --ds-ahead 4 --ds-split-ahead 2
~~~

`plan` prints commands for the Hugging Face CLI. `verify` reads each file in full, including the Git object header for files pinned by Git blob ID. OpenSSL computes the digests. Both launch commands default to a preview. `launch` prints a shell-quoted plan and `pair` prints JSON for the two RX4 experiments. Use `--run` to check permissions, input sizes and device availability before starting the process. Run `weights verify` separately after transfer or replacement.

The historical implementations in the [language experiment](../experiments/stream-languages/) measure a separate operation. Timing a local utility cannot establish model throughput.

For **DeepSeek V4.1 Flash**, add `--branch-cache 1` on both ranks to keep up to 1 GiB of extra conversation state per process in RAM. The option is off by default. See [measurements, memory checks and replay commands](../experiments/dialogue/README.md#return-to-a-branch-with-1-gib).

For **Muse Glimmer 1.5** use the [two-build instructions](../experiments/dialogue/README.md#return-to-a-branch-with-1-gib) to test early edits. Set `--defer-short-forks` during preparation and use `--read-ahead stride-draft --branch-cache 1` at launch on both hosts.

For **Flash Next**, see the [two-build check](../experiments/dialogue/README.md#flash-next-with-2-gib). Use `--defer-short-turns` during preparation and `--branch-cache 2` at launch. Match the read settings on both hosts for **Q2** (`qwen-fast-pair`, `--read-ahead line6`), **Q4** (`qwen-quality-pair`, `--read-ahead width-fixed`).

## Recheck the experiments

These commands work offline with the files in the repository. The prefix check also needs a C++20 compiler on the path. Set `CXX` to a single compiler executable if needed.

~~~bash
native/build/pages --check
native/build/report --all
native/build/streams --history
native/build/routes --published
native/build/streams --verify
native/build/report glm-prefix check
~~~

Use `report --help` for individual reports. For example, `report glm-q6 kernels` checks the saved timings and selection thresholds. The separate [GLM](../experiments/glm-q6/) and [Qwen4](../experiments/q8-rows/) GPU checks compile against an existing, trusted Ninja build. Both verify the patched translation unit first. Add `--run` only on an idle GPU. The [MiniMax inventory](../models/minimax-m31-flash/inventory.json) is sufficient for the payload estimate. To compare descriptors against five locally verified shards, use `report minimax-m31-flash footprint DIRECTORY`.

## Connect a paired client

The [optional macOS launcher](macos/) uses Objective-C++ for argument handling and environment setup. The eight paired models share one profile. Inference runs on the Linux stations.

## Time the stream

[Source](cli/measure.cpp) · [Request set](requests.jsonl) · [Server-side observer](events/)

```bash
native/build/measure 19561 deepseek-v41-flash < native/requests.jsonl > results.jsonl
```

The C++ client sends one request at a time to a loopback port using libcurl. It disables proxies and redirects. A complete stream needs a finish reason, token count and terminal marker. Timing starts immediately before the HTTP transfer. The rate uses the server completion count minus one and the time between the first and last nonempty deltas. The first request warms the model. The next ten prompts repeat in reverse for twenty measured requests.

Each input line has a short `task` and an OpenAI-compatible `body`. Expected token count, `expect`, `contains`, `tool` and `sha256` checks are optional. The digest covers visible text and assembled tool names and arguments, excluding reasoning text. A row failing a check sets a nonzero exit status. The output contains no answer text. Timings use seconds.

## Compare two routers

[Results and design](../experiments/stream-languages/#router-pair) · [Capture source](cli/routes.cpp) · [Statistics](src/routes.cpp)

For a live comparison, send both loopback endpoints to the **same running engine**. Keep the model resident and dedicate the endpoints to this experiment. Each endpoint must implement `/status` with its own completion timestamp, idle state, empty queue, current model ID and null running job. Set the ports and model ID to your local values. The output path must be new.

~~~sh
native/build/routes --control 18080 --candidate 18081 --model deepseek-v41-flash \
    --family deepseek --blocks 1 --out pair.json
native/build/routes --report pair.json
~~~

The client warms both routes, checks the resident ID and captures two passes of ten prompts. A block makes 40 measured calls. Model identity and process continuity should also be checked at the engine. A route change, busy endpoint, format error or digest mismatch fails the run. Only use complete captures from successful runs. `--published` checks the committed data file against its SHA-256 digest before recomputing the estimates.
