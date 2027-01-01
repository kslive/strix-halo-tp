# Qwen3.5-397B · Routing precision and DFlash

**[Home](../../README.md) · [Experiments](../../LAB.md) · [Archive](../../ARCHIVE.md) · [Models](../../MODELS.md)**

[Full repeat](#full-repeat) · [Paired screen](#paired-screen) · [Weights and draft](#weights-and-draft)

**Archived configuration.** See the [earlier measurements and limits](../../ARCHIVE.md).

**Two MS-S1 MAX systems, one answer at a time.** Does a larger draft pay for its extra work? Does a smaller router help when its stored values stay identical?

## Full repeat

| Router / draft | Dense overlay | Median | Pooled | Change | Wins | Text matches | Direct | Thinking |
|:--|:--|--:|--:|--:|--:|--:|--:|--:|
| F32 / Q4_K_M | reference | 24.95 | **24.72** | control | — | 20/20 | 17/24 | 24/24 |
| BF16 / Q4_K_M | reference | 25.78 | **25.33** | +2.47% | 15/20 | 2/20 | 17/24 | 24/24 |

Each run includes a warm-up, 20 timed requests, seven functional checks and 48 scored prompts. The second pass reverses the ten speed prompts. Rates for this round use 6,380 intervals. The reference is the full original control from the dense projection experiment.

## Paired screen

![Decode and draft acceptance by combination](../../assets/q397-router.svg)

| Router / draft | Dense overlay | Median | Pooled | Change | First token | Accepted / proposed | Wins | Same text |
|:--|:--|--:|--:|--:|--:|--:|--:|--:|
| F32 / Q4_K_M | reference | 24.80 | **24.62** | control | 766 ms | 1893/3873 (48.9%) | — | — |
| F32 / Q8_0 | reference | 25.04 | **24.22** | -1.63% | 785 ms | 1905/3827 (49.8%) | 3/10 | 2/10 |
| BF16 / Q4_K_M | reference | 25.77 | **25.20** | +2.35% | 780 ms | 1919/3786 (50.7%) | 8/10 | 1/10 |
| BF16 / Q8_0 | reference | 25.24 | **24.38** | -0.99% | 792 ms | 1909/3817 (50.0%) | 4/10 | 1/10 |

Changing only the draft changed pooled decode by **-1.63%** on F32 routers and **-3.26%** on BF16. Changing only the routers gave **+2.35%** with the Q4_K_M draft and **+0.65%** with Q8_0.

Rates are in tokens per second. The first-token column is the median latency. Each run starts a fresh server with a 262,144-token context and includes one warm-up followed by ten timed prompts. The control is the same screen used in the [dense projection experiment](../q397-dense/). Pooled decode divides 3,190 token intervals by the summed first-to-last time. The server reports accepted and proposed tokens for each request. Text matches compare digests at the same prompt position against F32 / Q4_K_M. This short screen has no strict answer checks. Small differences may be run-to-run noise.

| Request | F32 + Q4_K_M | F32 + Q8_0 | BF16 + Q4_K_M | BF16 + Q8_0 |
|:--|--:|--:|--:|--:|
| py_cache | 31.27 | 30.45 | 32.11 | 31.50 |
| en_sky | 25.56 | 26.15 | 25.92 | 24.89 |
| ts_queue | 32.30 | 32.50 | 30.90 | 30.55 |
| en_shop | 21.70 | 21.93 | 23.31 | 22.97 |
| ru_rail | 19.48 | 19.46 | 18.84 | 19.06 |
| go_pool | 30.74 | 28.12 | 30.84 | 29.75 |
| en_city | 21.25 | 21.05 | 21.63 | 19.60 |
| rust_csv | 33.00 | 31.86 | 34.34 | 32.35 |
| en_clock | 24.04 | 23.94 | 25.63 | 25.59 |
| ru_weather | 18.13 | 17.30 | 19.26 | 18.22 |

All 55 functional and scoring verdicts agreed with the control. Only 2 of 20 timed outputs matched byte-for-byte. The 2.47% pooled gain comes from one full comparison. We kept the original preset for reproducibility.

See the [numeric measurements](runs.json) and [report](../../native/src/overlays.cpp) for per-request rates, acceptance counts and digest equality flags. No answer text is stored in this repository.

## Weights and draft

We kept the 397B target and tested two independent changes.

* In [convert.cpp](convert.cpp), read 60 F32 routing matrices. Each tensor has 4,096 × 512 values. The converter rejects nonfinite inputs and any word whose low 16 bits are nonzero. All 125,829,120 values in this pinned target passed. Stored BF16 payload falls from 480 to 240 MiB per full copy. This preserves weight values exactly. Different device instructions or reductions can still change output.
* [derive q397](../../native/src/derive.cpp) assembles a standalone [Q8_0 DFlash](https://huggingface.co/Anbeeld/Qwen3.5-397B-A17B-DFlash-GGUF/tree/6ce950f6bcf8a73af590d2e65925c7e2c69844a8) with the same target embedding and output tensors as the original Q4_K_M draft. The derived file grows from 2,681,004,480 to 3,298,812,352 bytes. Both use a maximum of three proposals per step.

### Prepare on A

Read the [weight instructions](../../docs/WEIGHTS.md#qwen35-397b-standalone-draft) for the original draft and the [two-host setup](../../docs/RUN.md) for private links, RPC servers and the Bash array `pair`. Use the same verified five target shards on each machine. Only A needs the draft files. On B use `--q397-draft target-only` with the `plan` and `verify` commands.

```bash
set -eu
export MODEL=qwen35-397b-a17b
export ROOT="$HOME/strix-data"
native/build/weights plan "$MODEL" "$ROOT" --q397-draft q8_0
```

Review the printed pinned downloads. If the five target shards are already installed, only the [new draft](../../models/qwen35-397b-a17b/q8.json) is needed. After downloading, verify the sources and assemble the standalone file once.

```bash
native/build/weights verify "$MODEL" "$ROOT" --q397-draft q8_0
native/build/derive q397 "$ROOT" --q397-draft q8_0
export SRC_DIR="$PWD/work/routers" BUILD_DIR="$PWD/build/routers"
native/build/prepare --out "$SRC_DIR" llama-qwen
git -C "$SRC_DIR/llama-qwen" apply "$PWD/experiments/q397-dense/loader.patch"
git -C "$SRC_DIR/llama-qwen" apply "$PWD/experiments/q397-router/loader.patch"
bash tools/build.sh llama-qwen
bash experiments/q397-router/build.sh
LD_LIBRARY_PATH="$BUILD_DIR/llama-qwen/bin" "$BUILD_DIR/router-convert" \
  "$ROOT/large/qw397" "$ROOT/derived/q397-router.gguf"
```

The [loader change](loader.patch) is incremental over [q397-dense](../q397-dense/). The original F32 runs used only the dense loader patch. The BF16 runs used both. The replacement tensors stay in a separate file. The launcher checks compiled markers, sizes and SHA-256. The optional [compatibility checker](check.cpp) can also test the two dense overlays together with the BF16 router after [preparing both files](../q397-dense/#reproduce).

```bash
lib="$BUILD_DIR/llama-qwen/bin"
LD_LIBRARY_PATH="$lib" "$BUILD_DIR/router-check" \
  "$ROOT/large/qw397/UD-IQ4_XS/Qwen3.5-397B-A17B-UD-IQ4_XS-00001-of-00005.gguf" \
  "$ROOT/derived/q397-q4_0.gguf" "$ROOT/derived/q397-q5_0.gguf" \
  "$ROOT/derived/q397-router.gguf" "$lib/libggml-cpu.so"
```

### Run one configuration at a time

Start fresh RPC processes for each run. Launch the coordinator on A. The example uses Q8_0 with BF16. Omit `--q397-router bf16` for F32 and substitute `--q397-draft q4_k_m` for the original draft. Keep the explicit draft flag even in the control run to enable the same alias path. Leave the dense matrices at their original precision.

```bash
native/build/launch "$MODEL" http "${pair[@]}" --build "$BUILD_DIR" \
  --q397-draft q8_0 --q397-router bf16 --run
```

From another shell on A with the same `ROOT` and `MODEL`, choose a new output file for each run. The screen consists of a warm-up and ten sequential responses of 320 tokens. Use `--suite q397` for a 76-request round with answer checks.

```bash
native/build/bench --model "$MODEL" --family qwen --suite q397-screen \
  --out "$ROOT/q8-bf16-screen.jsonl"
native/build/report q397-router
```
