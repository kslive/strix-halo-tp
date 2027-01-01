# DeepSeek V4.1 Flash 1214 · UD-Q2_K_XL

**[Home](../../README.md) · [Models](../../MODELS.md) · [Setup](../../docs/README.md) · [C++ & HIP](../../PATCHES.md) · [Results](../../RESULTS.md)**

<details>
<summary>On this page</summary>

- [API and timings](#current-two-gpu-api)
- [Accelerated build](#accelerated-build)
- [Memory per GPU](../../MODELS.md#deepseek-memory-on-two-stations)
- [Does the model return a working patch?](#does-the-model-return-a-working-patch)
- [Window comparison on the original engine](#window-comparison-on-the-original-engine)
- [Baseline at 131,072 tokens](#baseline-at-131072-tokens)
- [What made it faster?](#what-made-it-faster)
- [Exact checks](#exact-checks)
- [Run it](#run-it)

</details>

[Build `deepseek41-q2-pair`](#accelerated-build) · [Preset](preset.json) · [Weights](weights.json) · [Connect the hosts](../../docs/RUN.md)

## Current two-GPU API

![Throughput by prompt family and time until the API is ready](../../assets/deepseek-1214-vff5f80defca0.svg)

<!-- api-snapshot -->
[Reference API test](../../experiments/verified-drafts/api/deepseek-v41-flash.json) · **42.68 tok/s** median across 20 responses, with a 1M window, temperature zero and reasoning off. Median time to the first token was 250 ms.

Pooled throughput reached **61.97** tok/s on code, **39.18** on prose and **45.94** overall. The 50 tok/s threshold was reached by 8 of 8 code replies and 0 of 12 prose replies.
<!-- /api-snapshot -->

This chart uses the reference launch. [Branch cache timings](../../experiments/dialogue/README.md#return-to-a-branch-with-1-gib) and [memory at load completion](../../MODELS.md#deepseek-memory-on-two-stations) come from a separate replay.

## Accelerated build

<!-- accelerated-source -->
**[Build the accelerated profile](../../experiments/verified-drafts/README.md#prepare-the-accelerated-engines)** · `deepseek41-q2-pair` · [Patch order and checksums](../../experiments/verified-drafts/profiles.json)

In the build guide, set `profile=deepseek41-q2-pair` on both hosts. To verify the patch files locally before you build, run `native/build/prepare --profile deepseek41-q2-pair --check` from the repository root.

[Final C++ patch](../../experiments/edit-cursor/deepseek.patch) · [Edit prediction](../../experiments/edit-cursor/README.md) · [56 paired requests](../../experiments/edit-cursor/results/deepseek.json) · [First draft patch](../../experiments/verified-drafts/deepseek.patch)

[Original engine versus the full profile](../../experiments/engine-pairs/README.md) · [Paired timing data](../../experiments/engine-pairs/results/deepseek.json)
<!-- /accelerated-source -->

**Returning to a previous conversation?** Add `--branch-cache 1` on both ranks for a 1 GiB RAM limit per process. [See the matched replay](../../experiments/dialogue/README.md#return-to-a-branch-with-1-gib). This optional setting is separate from the API timing above.

[C++ loader](../../experiments/deepseek-load/) · [Current API measurements](../../experiments/verified-drafts/api/deepseek-v41-flash.json) · [Prior 1M run](deployed.json) · [Original 131K run](speed.json) · [Quality checks](checks.json)

<details>
<summary>Related experiments on this model</summary>

[Prefix reuse test](../../experiments/dialogue/) · 2 GiB of RAM cache per process in the comparison. See the first visible text, total time and correction checks.

**[Earlier repeated-edit experiment](../../experiments/repeated-edits/)** · [Source](../../experiments/repeated-edits/rewrite.hpp) · [Engine patch](../../experiments/repeated-edits/deepseek.patch) · [56 paired requests](../../experiments/repeated-edits/results/deepseek.json) · [Previous schedule](../../experiments/block-schedule/) · [Earlier sampling run](../../experiments/block-schedule/sampling/deepseek.json)



[Long answers and kernel tests](../../experiments/deepseek-projections/) · Changing draft width raised pooled throughput from **44.88 to 45.72 tok/s** on 24 pairs of 1,024-token answers. Every pair matched.

[GPU transfers](../../experiments/deepseek-overlap/) · [First token and sampling](../../experiments/deepseek-overlap/SAMPLING.md) · [Earlier API and HIP trace](../../experiments/deepseek-pair/)

</details>

An earlier [API repeat](../../experiments/stream-languages/#deepseek-full) reached **39.87 tok/s median**. With the extra C++ stream reader it reached **39.75**. Both use the same ten prompts in forward and reverse order. The [model table](../../RESULTS.md#one-stream-on-two-machines) uses the [deployed 1M API run](../../experiments/verified-drafts/api/deepseek-v41-flash.json).

## Does the model return a working patch?

[![Hidden tests passed per task and reasoning budget](../../assets/repair.svg)](../../experiments/repair/)

The [repair experiment](../../experiments/repair/) graded 35 responses in isolated JavaScript runtimes. Off and Low each solved 7/8. Max stopped at the token limit in three cases even with 8,192 tokens. Repeating just those three cases at 16,384 tokens produced no complete patch. This small, local test covers one quantization and eight short functions. There is no matched cloud score.

## Window comparison on the original engine

| Allocated context | Code, tok/s | Prose, tok/s | Overall | Median | Median first token | Responses ≥50 |
| :-- | --: | --: | --: | --: | --: | --: |
| [131,072](speed.json) | 57.75 | 35.12 | **41.65** | 38.98 | 258 ms | 7/20 |
| [1,048,576](speed-1m.json) | **58.11** | 34.90 | **41.54** | 38.35 | 252 ms | 8/20 |

In this baseline run at 1M all eight code responses exceeded 50 tok/s. Prose ranged from 30.66 to 38.73. The 20 timed outputs matched the smaller window. All 76 checks including warm-ups and quality cases matched. These are short prompts in a large allocation.

With a [real long input](retrieval.json) of **1,045,271 tokens**, the model returned all three requested synthetic records in order. The first token took **15 min 39 s**. At 121,286 input tokens the same kind of check took 66.66 s to start. One success at each length measures retrieval on that sample. Plan for prefill separately from the decode figures above.

## Baseline at 131,072 tokens

Two 128 GB Ryzen AI Max+ 395 hosts, one Radeon 8060S per host, Gufo HIP tensor parallelism, RDMA and a DSpark draft. Both ranks had the same seven model shards. The [manifest](weights.json) pins the separate draft and optional vision projection. All nine local files were verified on each host, 340,688,805,085 bytes per copy. The text test made no vision requests. There is no single-host speed baseline for this checkpoint.

| 131,072 context · thinking off | Requests | Output tokens | Pooled tok/s | Range | ≥50 tok/s |
| :-- | --: | --: | --: | --: | --: |
| Python, TypeScript, Go and Rust | 8 | 2,560 | **57.75** | 49.68–66.92 | 7 |
| English prose | 8 | 2,560 | 33.88 | 29.79–39.21 | 0 |
| Russian prose | 4 | 1,280 | 37.89 | 35.64–39.76 | 0 |
| **All** | **20** | **6,400** | **41.65** | **29.79–66.92** | **7** |

Median request speed was **38.98 tok/s**. Median time to the first token was **258 ms** with the engine already loaded. The first ten prompts produced 41.46 tok/s and the reverse pass produced 41.84 tok/s. Every response reached 320 tokens, all with temperature zero. There was no simultaneous client. The 131,072 setting is allocated context. These speed tests used short inputs.

## What made it faster?

| Change | Baseline | With change | Comparison |
| :-- | --: | --: | :-- |
| DSpark · Python code | 25.44 tok/s | **61.53 tok/s** | Same 128-token answer |
| DSpark · Russian weather text | 25.23 tok/s | **35.71 tok/s** | Same 128-token answer |
| DSpark · both combined | 25.33 tok/s | **45.19 tok/s** | Two text streams, 254 token intervals |
| [Read the local part of each expert row](../../experiments/deepseek-load/) | 158.80 s | **67.70 s** | Mean start to API readiness, two runs per mode |

The [short pilot](pilot.json) used a 32,768 context. The first DSpark run included diagnostics. Both ranks used the same target and output limits as the target-only run. Visible answers, tool calls, output lengths and pass/fail results matched for all seven requests. The arithmetic reply included extra words in both configurations and failed the strict format check. The loader experiment measures a separate phase. Its benefit is quicker startup, especially on the second host. The short decode trials did not show a consistent additional gain from reading less data.

## Exact checks

| Six questions per group | Direct | Low effort |
| :-- | --: | --: |
| Arithmetic | 3 | 6 |
| Russian instructions | 4 | 6 |
| Predict code or SQL results | 2 | 6 |
| Data extraction | 6 | 6 |
| **Total** | **15 / 24** | **24 / 24** |
| Output tokens including reasoning | 71 | 1,581 |

The [questions and grader](../../bench/fixed24.json) cover short, verifiable tasks. Direct replies had a 112-token budget and low-effort replies had 1,024 tokens. No answer hit either cap. Direct tool calling and schema tests passed. These checks do not establish parity with any hosted model or measure success editing a software repository.

## Run it

The [two-host loader experiment](../../experiments/paired-load/#build-and-repeat) tested [shared SSD reads](../../experiments/paired-load/relay.patch) during startup. The commands below reproduce the earlier transfer experiment.

Build the [GPU transfer patch](../../experiments/deepseek-overlap/#reproduce) on the pinned Gufo RX4 tree. Use `V=combined` and run `bash "$D/combined/apply.sh" "$G"` at the patch step on both hosts. See the [variant and tests](../../experiments/deepseek-overlap/combined/). This includes the sliced loader. Follow [RUN](../../docs/RUN.md) for private control links, permissions and the shared 64-byte session file. Pick the actual RDMA rail on each machine. Use a private, absolute path for `ROOT`.

~~~bash
cmake -S native -B native/build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build native/build --parallel 4
ctest --test-dir native/build --output-on-failure
BIN=$PWD/native/build
MODEL=deepseek-v41-flash
"$BIN/weights" plan "$MODEL" "$ROOT"
# After fetching the pinned files on both machines
"$BIN/weights" verify "$MODEL" "$ROOT"
"$BIN/pair" "$MODEL" "$RANK" --root "$ROOT" --rail "$RAIL" \
  --build "$PWD/build/ds-combined" --context 1048576 --read-slice 1 \
  --ds-width 2 --ds-ahead 4 --ds-split-ahead 2 --run
~~~

Set `RANK=rank0` on A and `RANK=rank1` on B. Launch A first. Omit `--run` to print the command without starting an engine. The public alias is `deepseek-v41-flash` and the API listener is on loopback port 19561. The internal alias used for the measurements was normalized. The transport is explicitly RDMA. Check device windows on both ranks and the draft placement in the startup log.

To reproduce the earlier controls, build the [loader variant](../../experiments/deepseek-load/#build) and omit the `--ds-*` options. Use `--context 131072` for the smaller full run, `--context 32768` for the pilot, add `--no-draft` on both ranks for the target-only control, and keep the draft enabled for the loader comparison. For the speed series use the ten fixed [prompts](../../bench/prompts.json) in the order stored in [speed.json](speed.json) after one warm-up. Send the task as a user message with `stream=true`, usage enabled, temperature 0 and `max_tokens=320`. Request `chat_template_kwargs.enable_thinking=true` and `reasoning_effort=low` for the thinking checks.

Run `native/build/pages` to recompute the current API results offline. The original runs are available through `native/build/scores`.
