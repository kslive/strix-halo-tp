# MiniMax M3.1 Flash · UD-IQ3_S

**[Home](../../README.md) · [Models](../../MODELS.md) · [Archive](../../ARCHIVE.md) · [Experiments](../../LAB.md) · [Results](../../RESULTS.md)**

[What changed](#what-changed) · [Why decode is still expensive](#why-decode-is-still-expensive) · [Does drafting actually help?](#does-drafting-actually-help) · [Which draft to use](#which-draft-to-use) · [Reasoning budget](#reasoning-budget) · [What reached the user](#what-reached-the-user) · [Reproduce](#reproduce)

**Archived configuration.** See the [earlier measurements and limits](../../ARCHIVE.md).

> **Archived experiment.** The final DSpark repeat reached 16.96 tok/s median and 17.39 tok/s pooled. The fastest single prompt reached 21.40 tok/s. The scripts and settings below reproduce the GGUF experiments.

[Preset](preset.json) · [Weight checksums](weights.json) · [Patch](../../engines/llama-minimax/engine.patch) · [Build](../../docs/BUILD.md) · [Run](../../docs/RUN.md)

**Experimental · two systems · 1,000,000 configured positions · Q4_0 K/V**

The [archive](../../ARCHIVE.md) uses the **latest complete DSpark repeat**. It produced 16.96 tok/s at the median and 17.39 tok/s pooled. The median time to the first token was 1.34 s. The two measured runs used identical draft settings.

| DSpark run | Median tok/s | Pooled tok/s | First token | Direct checks | 128-token reasoning |
|:--|--:|--:|--:|--:|--:|
| [Draft comparison](drafts.json) | 16.82 | 17.16 | 1,392 ms | 10/24 | — |
| [Repeat against target-only](target.json) | **16.96** | **17.39** | **1,341 ms** | 9/24 | 24/24 |

The 20 timed responses matched by digest across DSpark runs. Their speed varied slightly. The direct exact-match results differed by one point. The [separate budget experiment](#reasoning-budget) also passed 24/24 at 128 reasoning tokens. Read [when DSpark helps](#does-drafting-actually-help) for the code and prose breakdown.

## What changed

### Attention-head partitioning and bounded query tiles

This is an experimental MiniMax-specific llama.cpp build. It splits attention work by head and keeps a separate key path for the sparse index. Its RPC port pair differs from the 397B profile.

| Part of the engine | Implementation |
| :-- | :-- |
| [Tensor layout](../../engines/llama-minimax/engine.patch#L32) | `GGML_MS_MX122=heads` enables the MiniMax layout in the meta backend. |
| [Expert reads](../../engines/llama-minimax/engine.patch#L128) | `GGML_MS_LOCAL136=mx31` selects the indexed MiniMax weight layout for remote loading. |
| [Small-context shortcut](../../engines/llama-minimax/engine.patch#L2202) | `GGML_MS_ALL127=1` skips the block-selection step when all applicable blocks fit in the top-16 set. This branch is bounded to 2,048 KV positions for this shape. |
| [Large-context path](../../engines/llama-minimax/engine.patch#L2325) | `GGML_MS_MX_TILE=64` limits the query tile for eligible shapes at 65,536 or more KV positions. The short output tests did not exercise a 65K user prompt. |

The experimental preset uses one million positions, a Q4_0 K/V cache and DSpark Q8_0 with two proposed tokens. Reasoning time must be reported separately.

## Why decode is still expensive

Although four of 128 routed experts are selected in each mixture layer, most of the per-token operations involve other weights. The attention projections and shared experts alone represent **7.95 GB** of stored tensors. Selecting four experts from each of the 57 routed layers adds about **5.12 GB**. This count uses the actual quantization formats, including their block metadata.

![MiniMax weight payload by operation](../../assets/minimax-weights.svg)

The example totals 15.80 decimal GB when all index projections and the output head run. It counts one embedding row. It excludes activation and KV traffic, replication and reuse between speculative tokens. Measuring memory traffic or predicting a hardware speed limit would require a separate device trace. The [draft comparison](#does-drafting-actually-help) measures end-to-end effects on these prompts.

The [inventory](inventory.json) groups 1,191 tensors by name, shape and format. The [calculation](../../native/src/inventory.cpp) checks their storage against the model loader's 175,442,135,040 bytes. Use the first command for an offline summary. The optional second command reads only the headers from your five verified source shards.

```bash
native/build/report minimax-m31-flash footprint
native/build/report minimax-m31-flash footprint "$ROOT/large/mx31/UD-IQ3_S"
```

## Does drafting actually help?

[![Code gained 27.47 percent. Prose lost 3.40 percent. Scatter plot of individual changes against draft acceptance.](../../assets/minimax-target.svg)](target.json)

On code, **yes for all eight responses**. On the six prose tasks, drafting helped on half of the twelve responses. DSpark proposed at most two tokens per step. The extra verification work was usually worthwhile when the target accepted most of those tokens.

| Prompts | Target only | With DSpark | Change | Accepted / proposed | DSpark wins |
|:--|--:|--:|--:|--:|--:|
| Python, TypeScript, Go, Rust | 16.28 | 20.75 | +27.47% | 1,464 / 2,168 | 8/8 |
| Explanations, articles, stories | 16.24 | 15.69 | −3.40% | 1,644 / 4,343 | 6/12 |
| **Full suite** | **16.26** | **17.39** | **+6.95%** | **3,108 / 6,511** | **14/20** |

These are **pooled decode rates** in tok/s, aggregating 319 intervals per response. The medians were **16.29** without speculation and **16.96** with DSpark. The [first DSpark run](drafts.json) reached 16.82 tok/s. The [archive](../../ARCHIVE.md) reports this separate repeat on the same weights. The first token took 1.193 s vs 1.341 s. Total wall time for the twenty requests fell from 416.2 s to 393.2 s. Combined APU energy averaged 12.48 vs 12.61 J/token.

Each mode ran the same [ten prompts](../../bench/prompts.json) in both directions. All 40 responses reached 320 visible tokens with reasoning disabled. The output digests **differed on all 20 pairs**. This measures speed on matched prompts. It does not establish identical outputs or a quality win. The repeated DSpark quality run passed 9/24 at zero budget and 24/24 at 128. The earlier series below passed 10/24 and 24/24.

### Run without a draft

Use the [same two RPC processes](../../docs/RUN.md) and add `--minimax-draft target-only` to **station A’s HTTP** launch command. The launcher omits every speculation option and checks only the five target shards. To verify those inputs on either station and recompute the comparison offline, run these from the repository root.

```bash
native/build/weights verify minimax-m31-flash "$HOME/strix-data" --minimax-draft target-only
native/build/report minimax-m31-flash
```

[Inspect all 20 pairs and the APU readings](target.json) · [See the speed command below](#reasoning-budget)

The [graph experiment](../../experiments/minimax-graphs/) reduced rebuilds from **1,153 to 114** for the same verification sequence. The two-proposal run still led on speed. A separate [Strix HIP build](../../engines/strix/) uses EXL3 and has its own transport checks. The numbers here come from the Vulkan pair.

## Which draft to use

[![MiniMax decode rate for both drafters on each of twenty 320-token responses](../../assets/minimax-drafts.svg)](drafts.json)

**DSpark won 19 of 20 comparisons** on this pair. Switching from DFlash2 with four proposals to DSpark with two raised median decode rate by **12.67%**. The two profiles made the same 14 mistakes on the 24 short questions. We use DSpark for this pilot.

| Draft | Proposals | Median tok/s | Pooled tok/s | First text | 20 requests | Both APUs | J/token | USB4 |
| :-- | --: | --: | --: | --: | --: | --: | --: | --: |
| DSpark Q8_0 | 2 | 16.82 | 17.16 | 1.39 s | 399.1 s | 203 W | 12.65 | 56.11 GiB |
| DFlash2 BF16 | 4 | 14.93 | 15.17 | 1.45 s | 449.3 s | 205 W | 14.39 | 72.86 GiB |

Both runs used UD-IQ3_S, Q4_0 K/V, 128-token microbatches, one stream, low effort and a zero reasoning budget. We held the target fixed and changed both drafter and proposal width. The tests ran in separate sessions, so these numbers measure the configurations together. A 1,000,000-position cache was allocated. Timed prompts were short.

**Energy per generated token fell 12.10%.** For each node we averaged its APU sensor readings during the twenty requests. We summed the two averages and multiplied by total request time, including prompt processing, then divided by 6,400 output tokens. Wall power and model loading are excluded. USB4 counts both directions across the two links on a single endpoint. [Measurements and sensor counts](drafts.json) · [Calculation](../../native/src/budgets.cpp)

### Try the other drafter

The regular preset uses DSpark. To try DFlash2, keep the target shards and fetch [this BF16 draft](https://huggingface.co/smalinin/MiniMax-M3.1-Flash-Q2_K-GGUF/blob/b76b284e12dc99ab9d6dc55d30fb2cc1f24f6f92/MiniMax-M3.1-Flash-DFlash2-BF16.gguf) on **A**, the host running HTTP. Keep the same five UD-IQ3_S shards on both hosts. [Pinned size and hash](dflash2.json)

```bash
export MODEL=minimax-m31-flash
export ROOT="$HOME/strix-data"
native/build/weights plan "$MODEL" "$ROOT" --minimax-draft dflash2
# Download the listed files you don't already have
native/build/weights verify "$MODEL" "$ROOT" --minimax-draft dflash2
```

Append `--minimax-draft dflash2` to the **HTTP** `native/build/launch` command in the [launch guide](../../docs/RUN.md). The RPC processes only require the target shards. The HTTP process uses `--spec-type draft-dflash2 --spec-draft-n-max 4`. Rerun the speed and quality commands below with new output names. Leave the selector out to use DSpark again.

## Reasoning budget

![MiniMax strict answers by category and median time to first visible text.](../../assets/minimax-budget.svg)

We used the same DSpark build, two proposals, Q4_0 K/V and `reasoning_effort=low`. The 24 [short questions](../../bench/fixed24.json) had the same order, input token counts, cached token counts and 1,024-token limit in both runs. The budget limits reasoning inside that response. Each setting was tested once. These numbers describe this small set of checks.

| Budget | Arithmetic | Russian | Code | Data | Passed | First text | Full response |
| --: | --: | --: | --: | --: | --: | --: | --: |
| 0 | 1/6 | 3/6 | 0/6 | 6/6 | **10/24** | 1.53 s | 1.71 s |
| 128 | 6/6 | 6/6 | 6/6 | 6/6 | **24/24** | 2.78 s | 2.95 s |

Times are medians. **1.25 seconds** of extra wait to first text corresponded to 14 additional passes, including all six code questions. A separate arithmetic control failed at zero and passed at 128. The tool call and JSON control passed in both. These quality results use a larger output allowance than the standard 112-token check in the main table.

At **zero** budget, a separate speed test completed 20 × 320 tokens with visible text and zero reported reasoning characters. Median **16.82 tok/s**, pooled **17.16 tok/s**, median time to first text **1.39 s**. There is no single-system control for this pilot. The speed figure belongs to the setting that missed 14 questions.

[Numeric rows](budget.json) · [Summary code](../../native/src/budgets.cpp) · [Request parameters](../../native/src/bench.cpp)

```sh
# From the repository root, offline
native/build/report minimax-m31-flash

# With both ranks and the HTTP server running
native/build/bench --model minimax-m31-flash --family minimax --suite speed --budget 0 --out speed-0.jsonl
for b in 0 128; do
  native/build/bench --model minimax-m31-flash --family minimax --suite budget --budget "$b" --out "budget-$b.jsonl"
done
```

## What reached the user

| 128-token reasoning budget · DSpark | All tokens/s | Visible after | Visible characters | Stop |
| :-- | --: | --: | --: | :-- |
| py_cache | 21.77 | 7.49 s | 3,576 | 1,024 limit |
| ru_rail | 17.22 | 9.13 s | 2,842 | 1,024 limit |
| en_sky | 16.65 | 2.32 s | 5,165 | 1,024 limit |
| ts_queue | 22.78 | 7.16 s | 3,862 | 1,024 limit |

In the uncapped-reasoning run DSpark generated 20.04 tok/s on Python and 19.85 tok/s on the railway prompt. Both spent all 2,048 tokens on reasoning with **zero visible characters**. With the 128-token budget, text appeared on all four long tasks. All four still reached the generation limit. Arithmetic, JSON, a tool call and retrieval from 4,578 input tokens passed separately.

[Trial rows](pilot.json) include both the no-draft control and the DSpark runs. Do not compare these rates with the 320-token plain-text chart.

## Reproduce

| Input | Source revision | Files |
| :-- | :-- | --: |
| model | [unsloth/MiniMax-M3.1-Flash-GGUF @ b17b7f54](https://huggingface.co/unsloth/MiniMax-M3.1-Flash-GGUF/tree/b17b7f5459c0b8f127ea12ee774409b282521d6a) | 5 |
| draft | [unsloth/MiniMax-M3.1-Flash-GGUF @ b17b7f54](https://huggingface.co/unsloth/MiniMax-M3.1-Flash-GGUF/tree/b17b7f5459c0b8f127ea12ee774409b282521d6a) | 1 |

From the repository root, prepare each engine once per host. Skip the first lines for trees you already prepared. The [weight guide](../../docs/WEIGHTS.md) describes the additional conversion steps.

```sh
native/build/prepare llama-minimax
bash tools/build.sh llama-minimax
```

On each station, set `ROOT` to an owner-only directory outside the clone. A holds the five target shards and the draft. On B, pass `--minimax-draft target-only` to both weight commands to omit the draft. Review each plan, fetch the files and verify them.

```bash
export MODEL=minimax-m31-flash
export ROOT="$HOME/strix-data"
native/build/weights plan "$MODEL" "$ROOT"
# After fetching the files
native/build/weights verify "$MODEL" "$ROOT"
```

**Station A needs a prepared header.** The pinned GGUF omits the indexer flags for this loader. Run `native/build/derive m31 "$ROOT"` on A after checking the weights. The HTTP launcher also prepares and verifies this file automatically. The [header check](../../docs/WEIGHTS.md#prepare-the-m31-indexer-metadata) explains the 12 missing tensors and includes the loader regression test. The four tensor files stay unchanged.

Follow the [two-host launch guide](../../docs/RUN.md) for the transport setup and role order. The launcher reads [preset.json](preset.json). Once the server is ready on A, run this check there.

```sh
native/build/bench --model minimax-m31-flash --family minimax --port 8080 --suite smoke --out minimax-m31-flash.jsonl
```
