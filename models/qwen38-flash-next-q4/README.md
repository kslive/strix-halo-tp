# Qwen3.8 Flash Next · UD-Q4_K_XL

[All models](../../README.md) · [Preset](preset.json) · [Weight checksums](weights.json) · [Patch](../../engines/gufo/engine.patch) · [Build](../../docs/BUILD.md) · [Run](../../docs/RUN.md)

**74.62 tok/s on two systems**　/　No matched single-station measurement　/　262,144 context

![Decode rates by prompt for Qwen3.8 Flash Next](../../assets/qwen38-flash-next-q4.svg)

The fastest prompt was **Rust · CSV parser** at 121.67 tok/s. The slowest was **RU · weather** at 57.82 tok/s.

## What changed

### Q4 expert sharding with overlapping decode work

This is the four-shard UD-Q4_K_XL build of Flash Next. Both stations hold the same source files. Each rank runs its part of the tensor-parallel decode and participates in the same verification schedule.

| Part of the engine | Implementation |
| :-- | :-- |
| [Four receive windows](../../engines/gufo/rx4.patch#L19) | This profile uses the RX4 transport on **both** ranks. It can post a receive one operation earlier after checking completion. Build `gufo-rx4` separately. |
| [Rank scheduling](../../engines/gufo/engine.patch#L5697) | `GUFO_MS_TP_OVERLAP=1` fixes the overlap policy across both ranks. |
| [Priming](../../engines/gufo/engine.patch#L5741) | `GUFO_MS_TP_PRIME=1` gates the priming path in the executor. |
| [Candidate screening](../../engines/gufo/engine.patch#L6375) | `GUFO_MS_TP_SCREEN` and `GUFO_MS_TP_SCREEN34` select the two-rank candidate path. |
| [Communication](../../engines/gufo/engine.patch#L14368) | `GUFO_MS_TP_PIN=1` requests CPU affinity for communication. The communicator uses it only on a compatible last-level cache topology. |

This checkpoint loads its own Q4 shards. The Q2 auxiliary conversion does not apply. Both Flash Next profiles use the same DFlash2 Q4_K_M weights.

## Measurement details

| Hardware | Median tok/s | Pooled tok/s | Median TTFT | Standard / 24 | Thinking / 24 |
| :-- | --: | --: | --: | --: | --: |
| Pair | 74.62 | 77.45 | 182 ms | 15 | 23 |

[Raw measurements](measurements.json) cover 20 sequential 320-token generations per configuration. The two sets of 24 strict checks use separate prompts. The comparison measures the whole configuration. Individual patches have no isolated gain assigned here.

**Near the context limit.** A separate input with 260,842 tokens produced 320 output tokens at 70.02 tok/s. This checks capacity and decode speed. Accuracy across the whole window requires its own test.

## Reproduce

| Input | Source revision | Files |
| :-- | :-- | --: |
| model | [unsloth/Qwen3.8-Flash-Next-GGUF @ d9620119](https://huggingface.co/unsloth/Qwen3.8-Flash-Next-GGUF/tree/d96201194f103c906994f283f504209dc8d2a10c) | 4 |
| draft | [incoai/Qwen3.8-Flash-Next-DFlash2-GGUF @ d56d2e82](https://huggingface.co/incoai/Qwen3.8-Flash-Next-DFlash2-GGUF/tree/d56d2e82bb0073892a57fe3100177cb078630b94) | 1 |

From the repository root, prepare each engine once per host. Skip the first lines for trees you already prepared. The [weight guide](../../docs/WEIGHTS.md) describes the additional conversion steps.

```sh
python3 tools/prepare.py gufo-rx4 muse
bash tools/build.sh gufo-rx4
```

On each station, set `ROOT` to an owner-only directory outside the clone. Review the pinned download commands, fetch those files, then check every input.

```bash
export MODEL=qwen38-flash-next-q4
export ROOT="$HOME/strix-data"
python3 tools/weights.py plan "$MODEL" "$ROOT"
# After fetching the files
python3 tools/weights.py verify "$MODEL" "$ROOT"
```

Follow the [two-host launch guide](../../docs/RUN.md) for the transport setup and role order. The launcher reads [preset.json](preset.json). Once the server is ready on A, run this check there.

```sh
python3 bench/stream.py --model qwen38-flash-next-q4 --family qwen --port 8080 --suite speed --out qwen38-flash-next-q4.jsonl
```
