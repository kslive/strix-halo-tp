# Muse Glimmer 1.5 30B · INT4

[All models](../../README.md) · [Preset](preset.json) · [Weight checksums](weights.json) · [Patch](../../engines/muse/engine.patch) · [Build](../../docs/BUILD.md) · [Run](../../docs/RUN.md)

**39.32 tok/s on two systems**　/　31.33 on one　/　**+25.48%**　/　1,048,576 context

![Decode rates by prompt for Muse Glimmer 1.5 30B](../../assets/muse-glimmer-15-30b.svg)

The fastest prompt was **Rust · CSV parser** at 119.57 tok/s. The slowest was **RU · railways** at 26.57 tok/s. The largest relative improvement was on **RU · railways** (20.75 → 26.57 tok/s).

## What changed

### Packed attention tiles for an INT4 target and assistant

Gufo loads the Muse extension. Its paired path converts local KV tiles, partitions the vocabulary projection and handles the initial prompt separately. This was a text-only run.

| Part of the engine | Implementation |
| :-- | :-- |
| [KV layout](../../engines/muse/engine.patch#L231) | Convert local KV heads using the extension’s normal conversion, including the final physical tile. |
| [Vocabulary](../../engines/muse/engine.patch#L425) | `GUFO_MS_TP_MU_VOC=both` selects the paired vocabulary configuration. |
| [Attention](../../engines/muse/engine.patch#L871) | `GUFO_MS_TP_MU47=1` enables the model-specific paired attention implementation. |
| [Prompt processing](../../engines/muse/engine.patch#L1206) | `GUFO_MS_TP_MU_PROMPT=1` enables the paired prompt path. |

The main weights and the assistant are separate INT4 directories. Install the Muse extension when building Gufo. This run used ten timed prompts in reverse order.

## Measurement details

| Hardware | Median tok/s | Pooled tok/s | Median TTFT | Standard / 24 | Thinking / 24 |
| :-- | --: | --: | --: | --: | --: |
| Single | 31.33 | 33.34 | 350 ms | 11 | 24 |
| Pair | 39.32 | 41.82 | 354 ms | 11 | 24 |

[Raw measurements](measurements.json) cover 10 sequential 320-token generations per configuration. The two sets of 24 strict checks use separate prompts. The comparison measures the whole configuration. Individual patches have no isolated gain assigned here.

**Near the context limit.** A separate input with 1,045,426 tokens produced 320 output tokens at 12.12 tok/s. This checks capacity and decode speed. Accuracy across the whole window requires its own test.

## Reproduce

| Input | Source revision | Files |
| :-- | :-- | --: |
| model | [meta-models/Muse-Glimmer-1.5-30B-INT4 @ a40eef96](https://huggingface.co/meta-models/Muse-Glimmer-1.5-30B-INT4/tree/a40eef960bfbb0afd41ced4ba1fc168f46d968bf) | 16 |
| draft | [meta-models/Muse-Glimmer-1.5-30B-INT4-assistant @ 1966a87a](https://huggingface.co/meta-models/Muse-Glimmer-1.5-30B-INT4-assistant/tree/1966a87abdb368b106ae19d1382667ecf6d0b928) | 7 |

From the repository root, prepare each engine once per host. Skip the first lines for trees you already prepared. The [weight guide](../../docs/WEIGHTS.md) describes the additional conversion steps.

```sh
python3 tools/prepare.py gufo muse
bash tools/build.sh gufo
```

On each station, set `ROOT` to an owner-only directory outside the clone. Review the pinned download commands, fetch those files, then check every input.

```bash
export MODEL=muse-glimmer-15-30b
export ROOT="$HOME/strix-data"
python3 tools/weights.py plan "$MODEL" "$ROOT"
# After fetching the files
python3 tools/weights.py verify "$MODEL" "$ROOT"
```

Follow the [two-host launch guide](../../docs/RUN.md) for the transport setup and role order. The launcher reads [preset.json](preset.json). Once the server is ready on A, run this check there.

```sh
python3 bench/stream.py --model muse-glimmer-15-30b --family muse --port 8080 --suite speed --out muse-glimmer-15-30b.jsonl
```
