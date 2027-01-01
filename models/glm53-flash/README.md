# GLM-5.3 Flash · AJ-IQ2_XXS

**[Home](../../README.md) · [Models](../../MODELS.md) · [Setup](../../docs/README.md) · [C++ & HIP](../../PATCHES.md) · [Results](../../RESULTS.md)**

[What changed](#what-changed) · [Measurement details](#measurement-details) · [How many candidates to verify](#how-many-candidates-to-verify) · [Client-side streaming](#client-side-streaming) · [Reproduce](#reproduce)

[Build `glm-pair`](#accelerated-build) · [Preset](preset.json) · [Weights](weights.json) · [Connect the hosts](../../docs/RUN.md)

<!-- profile -->
## Current two-GPU API

**35.64 tok/s median** · 35.43 pooled · 647 ms to first token · 1M context

<picture>
  <source media="(max-width: 600px)" srcset="../../assets/api-glm53-flash-small-vae4ec90facc5.svg">
  <img alt="Earlier and current two-GPU API decode rates by prompt" src="../../assets/api-glm53-flash-v454941213cf1.svg">
</picture>

The same ten prompts were run at two different times. Each answer has 320 tokens. Across all 20 requests, median decode went from **35.02** to **35.64 tok/s**. The current API generated tokens faster on 20 of 20 requests. Adding up the time from each request to its last token gives 196.88 s for the earlier run and 192.89 s for the current run.

The current profile passed 11/24 graded tasks with reasoning off and 21/24 with reasoning on. To estimate the tuning effect, use the matched engine tests below. They check the output of each response.

[Current API measurements](../../experiments/verified-drafts/api/glm53-flash.json) · [Procedure and patch](../../experiments/verified-drafts/api/). The same model ran on the installed binaries through a loopback endpoint. The engine experiments below retain their original timings.

### Matched engine tests

We compared `read8` with `base` using both hosts for one response. We ran each set once in each order. Throughput pools tokens and time after the first token. First-token times are medians.

| Test | Pooled tok/s before → after | First token, ms | Change | Faster prompts | Matched responses |
| :-- | --: | --: | --: | --: | --: |
| Tuning · 320 tokens | 35.16 → 35.47 | 660.7 → 649.6 | +0.88% | 10/10 | 20/20 |
| Other prompts · fresh | 34.51 → 34.68 | 694.8 → 694.3 | +0.47% | 11/12 | 24/24 |

We count a prompt as faster if its two responses together improved. A match requires the same output digest, token count and stop reason. The other prompts were held out during tuning and used a 1,024-token limit.

**Answer checks** · 2/4 basic checks, 11/24 with reasoning off and 21/24 with reasoning on. Across all 52 checks, 52 verdicts and 52 outputs matched the control.

Serving profile · `--read-ahead read8` · [Engine change](../../experiments/read-ahead/laguna/) · [Settings](../../experiments/read-ahead/profiles.json) · [Build and launch](../../experiments/read-ahead/METHOD.md) · [Results and controls](../../experiments/read-ahead/)

<details>
<summary>Reproduce the read-ahead test on both hosts</summary>

For the standard accelerated build, use [the full patch set](#accelerated-build). These commands reproduce only the earlier read-ahead comparison.

Start in the repository root with the [native tools](../../docs/BUILD.md) and [verified weights](../../docs/WEIGHTS.md). Use fresh directories for this build. The source preparation step checks the original engine patches first.

~~~bash
(
  set -eu
  export SRC_DIR="$PWD/work/read-glm53-flash-read8"
  export BUILD_DIR="$PWD/build/read-glm53-flash-read8"
  native/build/prepare --out "$SRC_DIR" gufo muse laguna
  bash experiments/read-ahead/apply.sh "$SRC_DIR/laguna" laguna
  bash tools/build.sh gufo
  bash tools/build.sh laguna
)
~~~

Set `ROOT` and `RAIL` and follow the [two-host setup](../../docs/RUN.md) for Laguna. Preview the command on each host. Use `rank0` on A and `rank1` on B. To start, append `--run` on A first, then on B.

~~~bash
ROLE=rank0  # rank1 on B
native/build/launch glm53-flash "$ROLE" --root "$ROOT" --rail "$RAIL" \
  --build "$PWD/build/read-glm53-flash-read8" --read-ahead read8
~~~

The launcher adds these settings to the original preset on both hosts.

~~~text
STRIX_GLM_Q6_ROWS=1
STRIX_KDA_MIB=8
STRIX_ROUTER_MIB=3
~~~

</details>
<!-- /profile -->

## Accelerated build

<!-- accelerated-source -->
**[Build the accelerated profile](../../experiments/verified-drafts/README.md#prepare-the-accelerated-engines)** · `glm-pair` · [Patch order and checksums](../../experiments/verified-drafts/profiles.json)

In the build guide, set `profile=glm-pair` on both hosts. To verify the patch files locally before you build, run `native/build/prepare --profile glm-pair --check` from the repository root.

[Final C++ patch](../../experiments/edit-cursor/glm.patch) · [Edit prediction](../../experiments/edit-cursor/README.md) · [56 paired requests](../../experiments/edit-cursor/results/glm.json) · [First draft patch](../../experiments/verified-drafts/glm.patch)

[Original engine versus the full profile](../../experiments/engine-pairs/README.md) · [Paired timing data](../../experiments/engine-pairs/results/glm.json)
<!-- /accelerated-source -->

[Patch](../../engines/laguna/engine.patch)

<details>
<summary>Related experiments on this model</summary>

[Partial prompt blocks on two GPUs](../../experiments/prompt-partition/)

</details>

## Earlier measurements

<details>
<summary>Original preset and per-prompt chart</summary>

**35.02 tok/s on two systems**　/　20.34 on one　/　**+72.20%**　/　1,048,576 context

[Decode rates by prompt for GLM-5.3 Flash](../../assets/glm53-flash.svg)

The fastest prompt was **Python · LRU cache** at 46.85 tok/s. The slowest was **EN · short story** at 27.73 tok/s. The largest relative improvement was on **EN · sky colour** (20.26 → 36.17 tok/s).

</details>

## What changed

### Split routed experts and overlap the shared branch

This profile uses a separate Laguna build with a two-rank transport library. The routed MoE work is split between the machines. The shared computation overlaps transfer of the per-token expert outputs. The merge retains the original slot order and final FP32 sum.

| Part of the engine | Implementation |
| :-- | :-- |
| [Shared branch](../../engines/laguna/engine.patch#L842) | Compute the shared branch while the peer transfers four routed expert outputs. The selected slots are kept in model order. |
| [Low-bit matvec](../../engines/laguna/engine.patch#L1624) | `GUFO_MS_GL_IQ109=mixed` selects the mixed kernel policy for this quantization. `GUFO_MS_GL_ROUTE21=1` enables the route-specific path. |
| [Two-rank session](../../engines/laguna/engine.patch#L2404) | The paired session reads the independent bootstrap and control sockets, then opens the transport with the selected RDMA device. |
| [Small Q4_K batches](../../engines/laguna/engine.patch#L3195) | `GUFO_MS_GL_QK23=geom` selects a geometry-specific HIP implementation through a linker wrapper. |

Use the Q4_K_M DFlash2 draft with the 1,048,576-token profile. The full window is a capacity target. Decode at the boundary is slower than short-prompt decode.

## Measurement details

These measurements describe the original run. The current API result is [at the top](#current-two-gpu-api).

The earlier pair ran **mode 1 of the [dense Q6_K patch](../../experiments/glm-q6/#reproduce)**. The deployed API delivered 35.02 tok/s median and 34.74 pooled on 20 short answers. The [previous run](../../experiments/glm-q6/previous-pair.json) delivered 34.13 and 34.23. The single-system reference is unchanged. Prompt length, generated count, visible output and grades were unchanged between those two paired runs. All 76 visible answers and tool calls matched the previous pair, including the warm-up. Reasoning traces were not compared.

The paired API and the previous direct test used different frontends. Use the [two interleaved controls](../../experiments/glm-q6/) to isolate the kernel effect of +1.14%. The two APU sensors averaged 235 W combined in the new speed run (7.235 J/token including time to first token). The longer context test below predates mode 1.

| Hardware | Median tok/s | Pooled tok/s | Median TTFT | Standard / 24 | Thinking / 24 |
| :-- | --: | --: | --: | --: | --: |
| Single | 20.34 | 21.92 | 787 ms | 11 | 21 |
| Pair | 35.02 | 34.74 | 661 ms | 11 | 21 |

[Raw measurements](measurements.json) cover 20 sequential 320-token generations per configuration. The two sets of 24 strict checks use separate prompts. The comparison measures the whole configuration. Individual patches have no isolated gain assigned here.

**Near the context limit.** A separate input with 1,045,294 tokens produced 320 output tokens at 15.84 tok/s. This checks capacity and decode speed. Accuracy across the whole window requires its own test.

**Draft comparison.** On four overlapping prompts, the first Q4 draft pass had a 38.90 tok/s median and Q8 gave 36.35. The Python coding prompt reached 48.61 tok/s with Q8 but both English prompts slowed down. The main table therefore keeps the Q4 draft.

## How many candidates to verify

The [prefix experiment](../../experiments/glm-prefix/) measures five alternatives to the stock selector. The strongest first-round setting improved pooled throughput by **0.54%** across the two rounds but lost one check with thinking enabled. The main result above uses the original policy. The [chart](../../assets/glm-prefix.svg) separates code, prose and single-request peaks.

The [dense Q6_K experiment](../../experiments/glm-q6/) replaces the batched vector path for selected shapes. A [32-case benchmark](../../assets/glm-q6.svg) measured a 9.12% median reduction in kernel time. In two matched rounds the full model improved from **34.28 to 34.68 tok/s (+1.14%)**. All four full runs passed 11/24 direct and 21/24 thinking checks. The [original preset](measurements.json) records the first single-host and paired runs. The [API section](#current-two-gpu-api) tracks the serving profile.

## Client-side streaming

The [stream-language comparison](../../experiments/stream-languages/) used four real responses from this model. Checking markers and boundaries in a replay took **640.88 µs in Python, 11.44 µs in C++ and 38.34 µs in Rust** per 320-token response. All 20 visible answers matched across the tested paths.

## Reproduce

[Build the faster two-host loader](../../experiments/striped-load/#build-and-repeat) · [C++ patch](../../experiments/striped-load/stripes.patch)

The commands below run the original preset. For the tuned variant, use the [profile and build instructions](#matched-engine-tests).

| Input | Source revision | Files |
| :-- | :-- | --: |
| model | [aj9o9/GLM-5.3-Flash-GGUF @ 07c62fcd](https://huggingface.co/aj9o9/GLM-5.3-Flash-GGUF/tree/07c62fcdeaf1c05d22bd123c3da8058a1b1e63e2) | 2 |
| draft | [Anbeeld/GLM-5.3-Flash-DFlash2-GGUF @ f3569acb](https://huggingface.co/Anbeeld/GLM-5.3-Flash-DFlash2-GGUF/tree/f3569acb7f9cee95e66d24442d75536eb00ab842) | 1 |

From the repository root, prepare each engine once per host. Skip the first lines for trees you already prepared. The [weight guide](../../docs/WEIGHTS.md) describes the additional conversion steps.

```sh
native/build/prepare gufo muse laguna
bash tools/build.sh gufo
bash tools/build.sh laguna
```

On each station, set `ROOT` to an owner-only directory outside the clone. Review the pinned download commands, fetch those files, then check every input.

```bash
export MODEL=glm53-flash
export ROOT="$HOME/strix-data"
native/build/weights plan "$MODEL" "$ROOT"
# After fetching the files
native/build/weights verify "$MODEL" "$ROOT"
```

Follow the [two-host launch guide](../../docs/RUN.md) for the transport setup and role order. The launcher reads [preset.json](preset.json). To reproduce the earlier Q6_K comparison, use the [patched build and launch recipe](../../experiments/glm-q6/#reproduce) with `MODE=1` on both machines. Once the server is ready on A, run this check there.

```sh
native/build/bench --model glm53-flash --family glm --port 8080 --suite speed --out glm53-flash.jsonl
```
