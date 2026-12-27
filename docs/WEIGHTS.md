# Weight layouts and conversions

Every model directory has a `weights.json` manifest. The registry name, commit, file path, byte count and checksum identify each input. Obtain the files from the publisher under its terms. The repository contains source code and numeric measurements only.

## Directory layout

Pick a private data root on each host. Each entry belongs at `ROOT/large/<directory>/<path>` using the two fields in the manifest. The same names can refer to different bytes across publishers. In particular, keep the 35B and 35B Uncensored targets separate. Use the same files on both ranks.

For GGUF and safetensors, compare the SHA-256 digest. For small files with a `git_blob` identifier use `git hash-object --no-filters FILE`. For the two Muse directories, retain the supporting configuration and tokenizer files alongside the weights.

## Engine-specific inputs

| Model | What the engine actually loads |
| :-- | :-- |
| [Qwen4 35B](../models/qwen4-35b-a3b/) | First target shard, DFlash2 Q4_K_M and a metadata-adjusted DBlaze FT helper with the target feature set to `hc_mixed` |
| [Uncensored](../models/qwen4-35b-a3b-uncensored/) | Different first target shard, same DFlash2 weights, no DBlaze attachment |
| [Flash Next Q2](../models/qwen38-flash-next-q2/) | Repacked auxiliary tensors and the original Q2_0 routed experts. The first converted shard is 40,084,637,472 bytes |
| [Flash Next Q4](../models/qwen38-flash-next-q4/) | All four UD-Q4_K_XL shards plus DFlash2 Q4_K_M |
| [Qwen3.8 27B](../models/qwen38-27b/) | UD-Q4_K_XL plus DFlash2 Q4_K_M |
| [GLM-5.3 Flash](../models/glm53-flash/) | Both AJ-IQ2_XXS shards and DFlash2 Q4_K_M |
| [Muse Glimmer](../models/muse-glimmer-15-30b/) | INT4 target directory and matching INT4 assistant directory |
| [Qwen3.5 397B](../models/qwen35-397b-a17b/) | Five target shards plus a standalone draft with the output and embedding tensors copied from target shard 2 |
| [MiniMax M3.1 Flash](../models/minimax-m31-flash/) | Five UD-IQ3_S shards and the DSpark Q8_0 draft |

## Reading a preset

The per-model `preset.json` is a record of the application flags and environment. The two Gufo sections correspond to ranks 0 and 1. A Vulkan preset has two RPC roles and an HTTP coordinator. The printed role arguments exclude the executable itself.

- `{model}` and `{draft}` point to the first GGUF shard or the model directory. Use the derived files above where indicated.
- `{tool_draft}` is the adjusted DBlaze file. `{rail}` is a local RDMA device name from `ibv_devices`.
- `{token}` refers to an owner-only file containing the same 64 random bytes on both Gufo ranks. Use an authenticated transfer and new bytes for a new run.
- For Vulkan, `{root}` points to the private data directory, `{nic}` is the chosen interface and `{paths}` contains its name, its local IPv6 link-local address and the peer IPv6 link-local address, separated by spaces. The peer reverses the address order.
- Use matching transport certificates on the two machines. Do not copy secret material to the repository.

Local aliases and ports are normalized. The chart describes decode throughput after warm-up. Optional derived caches affect loading time and require independent validation.
