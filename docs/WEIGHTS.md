# Weight layouts and conversions

**[Home](../README.md) · [Setup](README.md) · [Models](../MODELS.md) · [Build](BUILD.md) · [Launch](RUN.md) · [C++ & HIP](../PATCHES.md) · [Results](../RESULTS.md)**

[File layout](#directory-layout) · [Inputs by model](#engine-specific-inputs) · [Download and verify](#pinned-downloads) · [Qwen4](#qwen4-tool-draft) · [Flash Next Q2](#flash-next-q2-auxiliary-tensors) · [Archive](#archived-conversions)

[How DeepSeek splits memory and SSD reads between the two stations](../MODELS.md#deepseek-memory-on-two-stations)

Every model directory has a `weights.json` manifest. The registry name, commit, file path, byte count and checksum identify each input. Obtain the files from the publisher under its terms. The repository contains source code and numeric measurements only.

Build the [native tools](BUILD.md#build-the-local-tools) first. Run the examples from the repository root.

## Directory layout

Pick a private data root on each host. Each entry belongs at `ROOT/large/<directory>/<path>` using the two fields in the manifest. The same names can refer to different bytes across publishers. In particular, keep the 35B and 35B Uncensored targets separate. Use the same files on both ranks except where the model page specifies inputs for A alone.

For GGUF and safetensors, compare the SHA-256 digest. For small files with a `git_blob` identifier use `git hash-object --no-filters FILE`. For the two Muse directories, retain the supporting configuration and tokenizer files alongside the weights.

## Engine-specific inputs

| Model | What the engine actually loads |
| :-- | :-- |
| [Qwen4 35B](../models/qwen4-35b-a3b/) | First target shard, DFlash2 Q4_K_M and a metadata-adjusted DBlaze FT helper with the target feature set to `hc_mixed` |
| [Uncensored](../models/qwen4-35b-a3b-uncensored/) | Different first target shard, same DFlash2 weights, no DBlaze attachment |
| [Flash Next Q2](../models/qwen38-flash-next-q2/) | Repacked auxiliary tensors and the original Q2_0 routed experts. The first converted shard is 40,084,637,472 bytes |
| [Flash Next Q4](../models/qwen38-flash-next-q4/) | All four UD-Q4_K_XL shards plus DFlash2 Q4_K_M |
| [Qwen3.8 27B](../models/qwen38-27b/) | UD-Q4_K_XL plus DFlash2 Q4_K_M |
| [DeepSeek V4.1 Flash](../models/deepseek-v41-flash/) | Seven UD-Q2_K_XL shards, DSpark draft and BF16 projector. The [manifest](../models/deepseek-v41-flash/weights.json) lists 340,688,805,085 bytes per host. |
| [GLM-5.3 Flash](../models/glm53-flash/) | Both AJ-IQ2_XXS shards and DFlash2 Q4_K_M |
| [Muse Glimmer](../models/muse-glimmer-15-30b/) | INT4 target directory and matching INT4 assistant directory |

<details>
<summary>Archived configurations · GLM-5.4, Qwen3.5 397B and MiniMax</summary>

[Measurements and limitations](../ARCHIVE.md)

| Model | What the engine actually loads |
| :-- | :-- |
| [GLM-5.4](../models/glm54-pair/) | On A only, 19 [Compact IQ1M](../models/glm54-pair/weights.json) or [LoopAware IQ2](../models/glm54-pair/loop-iq2.json) shards, with an optional [DFlash2](../models/glm54-pair/dflash2.json) |
| [Qwen3.5 397B](../models/qwen35-397b-a17b/) | Five target shards plus a standalone draft with the output and embedding tensors copied from target shard 2 |
| [MiniMax M3.1 Flash](../models/minimax-m31-flash/) | Five UD-IQ3_S shards on A and B. DSpark Q8_0 or [DFlash2 BF16](../models/minimax-m31-flash/#which-draft-to-use) on A only |

</details>

## Pinned downloads

Use the [manifest tool](../native/cli/weights.cpp) on both hosts. It prints a shell-quoted download plan for the Hugging Face CLI. Inspect the commands, check free disk space, accept any publisher terms and run the relevant lines. Use a local credential store for restricted weights. Keep the data root outside the repository.

```bash
umask 077
export ROOT="$HOME/strix-data"
export MODEL=qwen4-35b-a3b
mkdir -p "$ROOT/conf"
native/build/weights plan "$MODEL" "$ROOT"
# After running the printed download commands
native/build/weights verify "$MODEL" "$ROOT"
native/build/weights paths "$MODEL" "$ROOT"
```

The verify command checks **source files**. The paths command shows what the engine will load after conversion. Four profiles use derivatives. Build these on each node, or copy your derived files through an authenticated channel to the same relative path on the other node and verify the checksums. The converters leave existing outputs intact. The MiniMax tool also verifies a previously prepared directory. Validation runs in release builds.

### Qwen4 tool draft

Only the standard 35B uses the extra DBlaze model. The [metadata converter](../native/src/derive.cpp) inserts the target feature field, recomputes alignment and checks the tensor data byte for byte. It leaves the original intact.

```bash
native/build/derive dblaze "$ROOT"
```

Expected output under `derived/db4` has SHA-256 `d48d6c0e9017f06154c803cd8c03704c7919f0f9a4849f8823f40896f913af72`.

### Flash Next Q2 auxiliary tensors

The Gufo extension reads the 144 Q2_0 routed expert tensors directly. The [repacker](../native/src/fast.cpp) and [C++ converter](../tools/fastconvert.cpp) convert selected auxiliary weights to Q8_0 and F32. Shard 2 stays byte-identical. Allow at least 70 GB of **additional** space in the data root. This converter needs the ggml library built by the Qwen Vulkan target, even though the serving engine is Gufo.

```bash
# Skip the first two commands if the Qwen Vulkan target is already built
native/build/prepare llama-qwen
bash tools/build.sh llama-qwen
bash tools/build-converter.sh
native/build/derive fast build "$ROOT" build
native/build/derive fast check "$ROOT" build
```

The expected SHA-256 of the first file under `derived/fast` is `bb3e425e0c674c9ff1d53fbcafb2ca4c59598a3e5679bee635c8f7b7fbc6261e`. The conversion also writes a numerical error summary to `derived/fast/proof.json`. The check command reads both original and derived files.

Continue with [running the pair](RUN.md).

## Reading a preset

The per-model `preset.json` is a record of the application flags and environment. The two Gufo sections correspond to ranks 0 and 1. A Vulkan preset has two RPC roles and an HTTP coordinator. The printed role arguments exclude the executable itself.

- `{model}` and `{draft}` point to the first GGUF shard or the model directory. Use the derived files above where indicated.
- `{tool_draft}` is the adjusted DBlaze file. `{rail}` is a local RDMA device name from `ibv_devices`.
- `{token}` refers to an owner-only file containing the same 64 random bytes on both Gufo ranks. Use an authenticated transfer and new bytes for a new run.
- For Vulkan, `{root}` points to the private data directory, `{nic}` is the chosen interface and `{paths}` contains its name, its local IPv6 link-local address and the peer IPv6 link-local address, separated by spaces. The peer reverses the address order.
- Use matching transport certificates on the two machines. Do not copy secret material to the repository.

Local aliases and ports are normalized. The chart describes decode throughput after warm-up. Optional derived caches affect loading time and require independent validation.

## Archived conversions

For [earlier profiles](../ARCHIVE.md) only. The eight current setups above do not use these conversions.

### MiniMax on two hosts

On **B** append `--minimax-draft target-only` to the plan and verify commands. On **A** use the default DSpark draft or pass `--minimax-draft dflash2` for the alternative. The [comparison](../models/minimax-m31-flash/#which-draft-to-use) includes the data, launch flag and both file hashes.

#### Prepare the M3.1 indexer metadata

On **A**, the HTTP launcher calls [derive m31](../native/src/mini.cpp) for all three draft choices. To prepare the files before starting any service, run the following command after the hash check.

```bash
native/build/derive m31 "$ROOT"
```

The pinned first GGUF contains only metadata. It lacks `minimax-m3.attention.indexer.types`. The loader assumes the first three dense layers have no indexer and accounts for 1,179 of the 1,191 tensors. Each of these layers actually has four indexer tensors. The helper adds a single UINT32 array of sixty ones, increments the metadata count from 58 to 59 and checks the exact result. The first file grows by 298 bytes to 8,243,630 bytes. Its new SHA-256 is `a4eb95316250353b8632a1bd0bba774df96c7531719e425b2a33dafaac361d4d`.

The directory `$ROOT/derived/mx31` holds the new first shard and hard links to the four original tensor shards. Keep these files read-only in use. The original weights and derived directory must be on the same filesystem. The helper refuses a different header, symbolic links or mismatched existing files. The two RPC roles continue to read the original tensor shards. Station B needs no derived directory.

<details>
<summary>Check both headers with the pinned loader, without GPU allocation</summary>

This regression test uses the default source and build directories. It expects one load failure on the unmodified input, followed by a successful metadata load with 60 layers and 175,442,135,040 tensor bytes. Look for `BOTH_CHECKED` at the end.

```bash
src="$PWD/work/llama-minimax"
lib="$PWD/build/llama-minimax/bin"
file=MiniMax-M3.1-Flash-UD-IQ3_S-00001-of-00005.gguf
c++ -O2 -std=c++17 -UNDEBUG -I"$src/ggml/include" -I"$src/include" \
  tools/check_m31.cpp -L"$lib" -lllama -lggml-base -lggml -o "$ROOT/check-m31"
LD_LIBRARY_PATH="$lib" "$ROOT/check-m31" \
  "$ROOT/large/mx31/UD-IQ3_S/$file" "$ROOT/derived/mx31/$file" "$lib/libggml-cpu.so"
```

</details>

### Qwen3.5 397B standalone draft

The [assembly tool](../native/src/derive.cpp) checks the source draft and target shard 2, copies the embedding and output tensors, then verifies the complete result before publishing the local file. Offsets are specific to the pinned inputs.

```bash
native/build/derive q397 "$ROOT"
```

Expected SHA-256 of `derived/q397-standalone.gguf` is `97facd26f4d7d738889b6bdf0c1dcf11738cbf1af79e3d1501b2cb643c4c4316`.

For the [Q8_0 and BF16 experiment](../experiments/q397-router/), use `--q397-draft q8_0` with `native/build/weights plan`, `native/build/weights verify` and `native/build/derive q397` on A. The prepared `derived/q397-q8-draft.gguf` has its own checksum. Both draft variants can coexist. Only HTTP on A uses a drafter. With either variant, use `--q397-draft target-only` for `plan` and `verify` on B.
