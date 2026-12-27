# GLM-5.3 Flash · AJ-IQ2_XXS

[All models](../../README.md) · [Preset](preset.json) · [Weight checksums](weights.json) · [Patch](../../engines/laguna/engine.patch) · [Build](../../docs/BUILD.md) · [Run](../../docs/RUN.md)

**35.02 tok/s on two systems**　/　20.34 on one　/　**+72.20%**　/　1,048,576 context

![Decode rates by prompt for GLM-5.3 Flash](../../assets/glm53-flash.svg)

The fastest prompt was **Python · LRU cache** at 46.85 tok/s. The slowest was **EN · short story** at 27.73 tok/s. The largest relative improvement was on **EN · sky colour** (20.26 → 36.17 tok/s).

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

The current pair ran **mode 1 of the [dense Q6_K patch](../../experiments/glm-q6/#reproduce)**. The deployed API delivered 35.02 tok/s median and 34.74 pooled on 20 short answers. The [previous run](../../experiments/glm-q6/previous-pair.json) delivered 34.13 and 34.23. The single-system reference is unchanged. Prompt length, generated count, visible output and grades were unchanged between those two paired runs. All 76 visible answers and tool calls matched the previous pair, including the warm-up. Reasoning traces were not compared.

The paired API and the previous direct test used different frontends. Use the [two interleaved controls](../../experiments/glm-q6/) to isolate the kernel effect of +1.14%. The two APU sensors averaged 235 W combined in the new speed run (7.235 J/token including time to first token). The longer context test below predates mode 1.

| Hardware | Median tok/s | Pooled tok/s | Median TTFT | Standard / 24 | Thinking / 24 |
| :-- | --: | --: | --: | --: | --: |
| Single | 20.34 | 21.92 | 787 ms | 11 | 21 |
| Pair | 35.02 | 34.74 | 661 ms | 11 | 21 |

[Raw measurements](measurements.json) cover 20 sequential 320-token generations per configuration. The two sets of 24 strict checks use separate prompts. The comparison measures the whole configuration. Individual patches have no isolated gain assigned here.

**Near the context limit.** A separate input with 1,045,294 tokens produced 320 output tokens at 15.84 tok/s. This checks capacity and decode speed. Accuracy across the whole window requires its own test.

**Draft comparison.** On four overlapping prompts, the first Q4 draft pass had a 38.90 tok/s median and Q8 gave 36.35. Python improved to 48.61 with Q8 but both English prompts slowed down. The main table therefore keeps the Q4 draft.

## How many candidates to verify

The [prefix experiment](../../experiments/glm-prefix/) measures five alternatives to the stock selector. The strongest first-round setting improved pooled throughput by **0.54%** across the two rounds but lost one check with thinking enabled. The main result above uses the original policy. The [chart](../../assets/glm-prefix.svg) separates code, prose and single-request peaks.

The [dense Q6_K experiment](../../experiments/glm-q6/) replaces the batched vector path for selected shapes. A [32-case benchmark](../../assets/glm-q6.svg) measured a 9.12% median reduction in kernel time. In two matched rounds the full model improved from **34.28 to 34.68 tok/s (+1.14%)**. All four full runs passed 11/24 direct and 21/24 thinking checks. The main table above retains the original one- and two-machine comparison.

## Client-side streaming

The [stream-language comparison](../../experiments/stream-languages/) used four real responses from this model. Checking markers and boundaries in a replay took **640.88 µs in Python, 11.44 µs in C++ and 38.34 µs in Rust** per 320-token response. All 20 visible answers matched across the tested paths.

## Reproduce

| Input | Source revision | Files |
| :-- | :-- | --: |
| model | [aj9o9/GLM-5.3-Flash-GGUF @ 07c62fcd](https://huggingface.co/aj9o9/GLM-5.3-Flash-GGUF/tree/07c62fcdeaf1c05d22bd123c3da8058a1b1e63e2) | 2 |
| draft | [Anbeeld/GLM-5.3-Flash-DFlash2-GGUF @ f3569acb](https://huggingface.co/Anbeeld/GLM-5.3-Flash-DFlash2-GGUF/tree/f3569acb7f9cee95e66d24442d75536eb00ab842) | 1 |

From the repository root, prepare each engine once per host. Skip the first lines for trees you already prepared. The [weight guide](../../docs/WEIGHTS.md) describes the additional conversion steps.

```sh
python3 tools/prepare.py gufo muse laguna
bash tools/build.sh gufo
bash tools/build.sh laguna
```

On each station, set `ROOT` to an owner-only directory outside the clone. Review the pinned download commands, fetch those files, then check every input.

```bash
export MODEL=glm53-flash
export ROOT="$HOME/strix-data"
python3 tools/weights.py plan "$MODEL" "$ROOT"
# After fetching the files
python3 tools/weights.py verify "$MODEL" "$ROOT"
```

Follow the [two-host launch guide](../../docs/RUN.md) for the transport setup and role order. The launcher reads [preset.json](preset.json). To match the current pair, use the [patched build and launch recipe](../../experiments/glm-q6/#reproduce) with `MODE=1` on both machines. Once the server is ready on A, run this check there.

```sh
python3 bench/stream.py --model glm53-flash --family glm --port 8080 --suite speed --out glm53-flash.jsonl
```
