# Qwen3.5-397B · Dense projection precision

**[Home](../../README.md) · [Experiments](../../LAB.md) · [Archive](../../ARCHIVE.md) · [Models](../../MODELS.md)**

[Full repeat](#full-repeat) · [Per-task pooled decode](#per-task-pooled-decode) · [What changes on disk](#what-changes-on-disk) · [Reproduce](#reproduce)

**Archived configuration.** See the [earlier measurements and limits](../../ARCHIVE.md).

**Experimental.** The same pair of MS-S1 MAX systems generated one answer at a time. Moving 375 matrices from Q8_0 to Q4_0 changed pooled decode from **24.72 to 27.28 tok/s**. The output digest matched the control on 0 of 20 timed requests. Keep the [reference recipe](../../models/qwen35-397b-a17b/) when comparing model behaviour. These overlays change model weights and remain opt-in.

![Decode, answer checks and latency by precision](../../assets/q397-dense.svg)

## Full repeat

Each of the three runs used a fresh server, the UD-IQ4_XS target, a 262,144-token context and the same three-proposal DFlash setup. One warm-up preceded 20 sequential 320-token responses, seven functional checks and 48 strict prompts. Every speed prompt appeared twice, with the second pass in reverse order. Time to first token (TTFT) is the median. Pooled decode divides 6,380 token intervals by their combined first-to-last time. The percentage is relative to the Q8_0 control in this run.

| Dense format | Median tok/s | Pooled tok/s | Pooled change | TTFT | Faster | Identical output | Standard | Thinking |
|:--|--:|--:|--:|--:|--:|--:|--:|--:|
| Q8_0 | 24.95 | 24.72 | ref | 778 ms | — | — | 17/24 | 24/24 |
| Q5_0 | 26.55 | 26.56 | +7.45% | 775 ms | 20/20 | 2/20 | 17/24 | 22/24 |
| Q4_0 | 27.75 | 27.28 | +10.34% | 772 ms | 18/20 | 0/20 | 17/24 | 22/24 |

We scored the same 24 prompts with thinking disabled and enabled. A longer answer can hit the generation limit even when the underlying task is simple. A digest change alone says nothing about whether an answer is correct. The following entries show every changed pass/fail decision.

- **Q5_0** lost `think_spot_05` (727 → 1024 tokens), lost `think_spot_18` (619 → 1024 tokens).
- **Q4_0** lost `think_spot_03` (940 → 1024 tokens), lost `think_spot_05` (727 → 1024 tokens).

| Format | Accepted draft tokens | Proposed | Accepted | Other checks | Verdicts matching Q8_0 |
|:--|--:|--:|--:|--:|--:|
| Q8_0 | 3,786 | 7,746 | 48.88% | 7/7 | 55/55 |
| Q5_0 | 3,800 | 7,690 | 49.41% | 7/7 | 53/55 |
| Q4_0 | 3,788 | 7,746 | 48.90% | 7/7 | 53/55 |

The seven other checks cover a tool call, arithmetic, JSON, sorting, arithmetic with reasoning, and two lookups of the same record in a list of 620 entries. The counts for draft tokens cover the timed prompts only. [Measurements](runs.json) retain per-request timings, token counts, verdicts and equality flags. Output text stays private.

## Per-task pooled decode

| Task | Q8_0 | Q5_0 | Q4_0 | Q5_0 change | Q4_0 change |
|:--|--:|--:|--:|--:|--:|
| py_cache | 31.51 | 33.28 | 34.45 | 5.6% | 9.3% |
| en_sky | 26.18 | 28.17 | 30.23 | 7.6% | 15.5% |
| ts_queue | 32.33 | 34.73 | 36.78 | 7.4% | 13.8% |
| en_shop | 21.80 | 22.15 | 24.32 | 1.6% | 11.6% |
| ru_rail | 19.64 | 20.23 | 19.40 | 3.0% | -1.2% |
| go_pool | 30.42 | 33.30 | 32.81 | 9.5% | 7.9% |
| en_city | 21.13 | 23.27 | 24.03 | 10.1% | 13.8% |
| rust_csv | 33.14 | 35.15 | 37.69 | 6.0% | 13.7% |
| en_clock | 24.04 | 25.25 | 25.67 | 5.1% | 6.8% |
| ru_weather | 18.24 | 21.53 | 21.26 | 18.1% | 16.6% |

The earlier ten-prompt screen gave 24.62 / 26.10 / 27.33 tok/s pooled in Q8_0, Q5_0 and Q4_0 order. The [report](../../native/src/overlays.cpp) recomputes both rounds separately. These small samples are useful for choosing what to test. They do not establish equivalence across arbitrary tasks.

```bash
native/build/report q397-dense
```

## What changes on disk

The [converter](convert.cpp) reads the original five UD-IQ4_XS shards without editing them. It creates a new file containing only the selected replacement matrices. Blocks of 32 source values share one FP16 scale. The fitter tries both scale signs and two starting magnitudes. It alternates integer rounding and a least-squares scale fit three times per candidate and keeps the best result after rounding the scale to FP16. This introduces additional error. The per-family relative RMS values in [precision.json](precision.json) measure the reconstruction error of the weights. Answer quality is measured separately.

| Load scope | Replaced tensors | Original Q8_0 | Q5_0 saved | Q4_0 saved |
|:--|--:|--:|--:|--:|
| `all` | 375 | 7,713.75 MiB | 2,722.50 MiB | 3,630.00 MiB |
| `mixed` | 285 | 4,335.00 MiB | 1,530.00 MiB | 2,040.00 MiB |
| `mixer` | 90 | 3,060.00 MiB | 1,080.00 MiB | 1,440.00 MiB |

`mixer` selects attention gates and state-space output matrices. `mixed` also includes the shared experts and attention output. `all` adds fused and separate Q/K/V projections. The [loader](loader.patch) checks the source, layout, data type, sizes, and matrix counts. The routed experts, token embedding, vocabulary projection and DFlash weights come from the original files. The converter needs the five pinned files. The [checker](check.cpp) validates all six loaded sizes without allocating model buffers and exercises two rejection paths. Savings refer to tensor bytes, before runtime buffers and replication. All three scopes load from the same overlay of their respective precision.

## Reproduce

Use the [base model recipe](../../models/qwen35-397b-a17b/#reproduce) for weights, the standalone draft and both RPC servers. On station A, in a fresh source and build directory, add the loader patch to the prepared tree. The control and experimental runs all use this same binary.

```bash
set -eu
export MODEL=qwen35-397b-a17b
export ROOT="$HOME/strix-data"
export SRC_DIR="$PWD/work/dense" BUILD_DIR="$PWD/build/dense"
native/build/prepare --out "$SRC_DIR" llama-qwen
git -C "$SRC_DIR/llama-qwen" apply "$PWD/experiments/q397-dense/loader.patch"
bash tools/build.sh llama-qwen
bash experiments/q397-dense/build.sh
```

Allow 10 GB of free space for both derived files. Use the same compiler, build flags and CPU generation when comparing file checksums. Existing output files are never overwritten.

```bash
mkdir -p "$ROOT/derived"
(
  export LD_LIBRARY_PATH="$BUILD_DIR/llama-qwen/bin"
  for q in q5_0 q4_0; do
    OMP_NUM_THREADS=8 "$BUILD_DIR/dense-convert" \
      "$ROOT/large/qw397" "$ROOT/derived/q397-$q.gguf" "$q"
  done
  "$BUILD_DIR/dense-check" \
    "$ROOT/large/qw397/UD-IQ4_XS/Qwen3.5-397B-A17B-UD-IQ4_XS-00001-of-00005.gguf" \
    "$ROOT/derived/q397-q4_0.gguf" "$ROOT/derived/q397-q5_0.gguf" \
    "$LD_LIBRARY_PATH/libggml-cpu.so"
)
```

Follow the [two-host setup](../../docs/RUN.md) to define the Bash array `pair` on A and start the RPC servers. Replace only the HTTP launch command. First use `reference`, then repeat with `q5_0` and `q4_0`, stopping the previous coordinator and starting with fresh RPC processes for each run. The [launcher](../../native/src/launch.cpp) verifies the loader and checks the requested overlay against its pinned size and SHA-256. A custom file with a different digest requires a separate review.

```bash
mode=reference
native/build/launch "$MODEL" http "${pair[@]}" \
  --build "$BUILD_DIR" --q397-dense "$mode" --run
```

On A in another shell with the same model name, root and mode, run the 76-request sequence. The output path must be new.

```bash
native/build/bench --model "$MODEL" --family qwen --suite q397 \
  --out "$ROOT/dense-$mode.jsonl"
```

To select fewer matrices, append `--q397-scope mixed` or `--q397-scope mixer` to an experimental HTTP launch. Leave out the scope flag for `reference`. The unmodified production launcher uses neither experimental flag.
