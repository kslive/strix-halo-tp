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
