# Native tools

[Build the engines](../docs/BUILD.md) · [DeepSeek 1214](../models/deepseek-v41-flash/) · [Qwen4 RDMA test](../experiments/rdma-ready/)

Run these commands from the repository root with Rust 1.90 or later. They build local tools with the checked-in dependency lock. Keep the executable in a checkout with the same model manifests and patches.

~~~bash
cargo test --locked --manifest-path native/Cargo.toml
cargo build --locked --manifest-path native/Cargo.toml --release --bins
BIN=$PWD/native/target/release
"$BIN/scores"
~~~

| Program | Use |
| :-- | :-- |
| `pages` | Check both front pages, active and archived results, engine digests and speed charts. Use `--write` to rebuild from measured streams. |
| `measure` | Time an OpenAI-compatible stream on loopback and validate token counts and optional answer checks. |
| `scores` | Recompute the DeepSeek pilot and both 20-request series, plus eleven Qwen4 RDMA runs. Checks request ordering, timing and lengths. No GPU or model files needed. |
| `weights` | Print download commands, locate runtime inputs or verify the pinned contents of all model files. |
| `prepare` | Fetch the pinned engine commits and verify and apply the patch layers. Accepts an optional local Git mirror with one directory per engine. |
| `pair` | Preview or start either rank in the DeepSeek loader and Qwen4 RDMA experiments. |

~~~bash
"$BIN/weights" plan deepseek-v41-flash "$ROOT"
"$BIN/weights" paths deepseek-v41-flash "$ROOT"
"$BIN/weights" verify deepseek-v41-flash "$ROOT"
"$BIN/prepare" --out work/example gufo-rx4 muse
"$BIN/pair" deepseek-v41-flash rank0 --root "$ROOT" --rail "$RAIL" --context 1048576 --build build/deepseek
~~~

`plan` prints commands for the Hugging Face CLI. `verify` reads each file in full, including the Git object header for files pinned by Git blob ID. It uses standard Rust digest libraries. `pair` defaults to preview and runs only with `--run`. It checks input sizes and private session-file permissions during launch. Run `weights verify` separately after transfer or replacement.

The C++ scanner and Rust stream reader in the [language experiment](../experiments/stream-languages/) measure a separate operation. Timing a local utility cannot establish model throughput.

## Connect a paired client

The [optional macOS launcher](macos/) uses Objective-C++ for argument handling and environment setup. The eight paired models share one profile. Inference runs on the Linux stations.

## Time the stream

[Source](src/bin/measure.rs) · [Request set](requests.jsonl) · [Server-side observer](events/)

```bash
cargo build --release --locked --manifest-path native/Cargo.toml --bin measure
native/target/release/measure 19561 deepseek-v41-flash < native/requests.jsonl > results.jsonl
```

The Rust client takes a port and a model alias. It uses the system curl on loopback with proxying and curl configuration disabled, reads the stream incrementally and requires a finish reason, token count and terminal marker. Each request starts a new curl process. That overhead counts toward the first-token time. Rates use the intervals between the first and last nonempty deltas, with the server's completion count. The first request warms the model. The next ten prompts repeat in reverse for twenty measured requests.

Each input line has a short `task` and an OpenAI-compatible `body`. Expected token count, `expect`, `contains`, `tool` and `sha256` checks are optional. The digest covers visible text and assembled tool names and arguments, excluding reasoning text. A row failing a check sets a nonzero exit status. The output contains no answer text. Timings use seconds.
