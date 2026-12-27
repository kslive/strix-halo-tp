# MiniMax M3.1 Flash · UD-IQ3_S

[All models](../../README.md) · [Preset](preset.json) · [Weight checksums](weights.json) · [Patch](../../engines/llama-minimax/engine.patch) · [Build](../../docs/BUILD.md) · [Run](../../docs/RUN.md)

**Experimental · two systems · 1,000,000 configured positions · Q4_0 K/V**

The rate includes reasoning tokens. This profile is outside the fixed-length speed chart.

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
python3 tools/prepare.py llama-minimax
bash tools/build.sh llama-minimax
```

On each station, set `ROOT` to an owner-only directory outside the clone. Review the pinned download commands, fetch those files, then check every input.

```bash
export MODEL=minimax-m31-flash
export ROOT="$HOME/strix-data"
python3 tools/weights.py plan "$MODEL" "$ROOT"
# After fetching the files
python3 tools/weights.py verify "$MODEL" "$ROOT"
```

Follow the [two-host launch guide](../../docs/RUN.md) for the transport setup and role order. The launcher reads [preset.json](preset.json). Once the server is ready on A, run this check there.

```sh
python3 bench/stream.py --model minimax-m31-flash --family minimax --port 8080 --suite smoke --out minimax-m31-flash.jsonl
```
