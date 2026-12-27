# Building the engines

[Results](../README.md) · [Source lock](../engines/lock.json) · [Weight layouts](WEIGHTS.md)

The patches target Linux x86-64 on AMD Strix Halo. Use two matching source trees. Initial checks were done on Radeon 8060S with the RADV Vulkan driver, Vulkan 1.4.341, GNU C++ 15.2, a Clang 24 HIP compiler and the gfx1151 target.

## Choose a path

| Model | Prepare | Build |
| :-- | :-- | :-- |
| Qwen4 35B, Flash Next Q4 | `python3 tools/prepare.py gufo-rx4 muse` | `bash tools/build.sh gufo-rx4` |
| Flash Next Q2 | `python3 tools/prepare.py gufo-rx4 muse llama-qwen` | `bash tools/build.sh gufo-rx4` and `bash tools/build.sh llama-qwen` for the converter |
| Qwen4 Uncensored, Qwen3.8 27B, Muse, DeepSeek | `python3 tools/prepare.py gufo muse` | `bash tools/build.sh gufo` |
| GLM-5.3 Flash | `python3 tools/prepare.py gufo muse laguna` | Build Gufo first, then `bash tools/build.sh laguna` |
| Qwen3.5 397B | `python3 tools/prepare.py llama-qwen` | `bash tools/build.sh llama-qwen` |
| MiniMax M3.1 Flash | `python3 tools/prepare.py llama-minimax` | `bash tools/build.sh llama-minimax` |
| [MiniMax EXL3 pilot](../engines/strix/) | `python3 tools/prepare.py strix strix-trellis` | `bash tools/build-strix.sh` |

Run preparation once per tree. A nonempty destination stops the checkout. Use `--out` with the preparation tool and set `SRC_DIR` on the build command for an alternate location. Set `JOBS` for parallel compilation and `BUILD_DIR` for an alternate build root. Additional arguments after the engine go to CMake.

## Two Gufo transports

The standard build uses three receive windows. The [RX4 overlay](../engines/gufo/rx4.patch) makes the next receive eligible one step earlier. It changes the wire version. Keep the two binaries together in separate build directories and always use the same one on both ranks. A mixed pair will fail the handshake. `tools/launch.py` selects the binary from each preset.

Preparation of `gufo-rx4` applies the base Gufo diff first, then the RX4 overlay in a separate checkout. If `work/muse` already exists, omit `muse` from the preparation command. The normal Gufo build is still the prerequisite for Laguna.

## Linux prerequisites

- Git, CMake, Ninja, a C++20 compiler and Python 3.11 or newer. The published timing analysis itself only needs Python.
- Vulkan builds use the Vulkan headers, loader and `glslc`, OpenSSL 3 development files and libibverbs development files. The custom transport uses verbs directly. Keep the upstream `GGML_RPC_RDMA` setting from [build.sh](../tools/build.sh).
- Gufo requires the HIP toolchain, hipBLAS, hipBLASLt, rocWMMA including its internal headers, OpenMP, Rust/Cargo, ICU, Opus, UUID, libibverbs and the upstream dependencies. The pinned Gufo CMake checks for XRT coreutil even on GPU-only runs. Follow the [Gufo build notes at this commit](https://github.com/gufo-org/gufo/tree/b69ed7ec661604c1f813e79c78694ef02f7a9810).
- Laguna also checks the development files for curl, OpenSSL, JPEG, PNG, WebP and zlib. Set `ROCM_PATH` when ROCm is outside `/opt/rocm`. For split development packages, point `-DROCWMMA_INCLUDE_DIR=` to a directory containing both `rocwmma/rocwmma.hpp` and `rocwmma/internal/accessors.hpp`.
- For Gufo and Laguna, use a matching HIP compiler and runtime. Supply local SDK roots with `-DCMAKE_PREFIX_PATH=` if the installation is not in the default locations.

## Why separate trees

The two Vulkan variants share the same upstream revision. Their tensor partitions and RPC layouts differ. Never apply the two diffs on top of each other or mix binaries across them.

Gufo statically integrates the Muse extension. Laguna links a separate [transport library](../engines/laguna/transport/) to Gufo’s distributed and platform archives. Keep `CMAKE_POSITION_INDEPENDENT_CODE=ON` on Gufo. The GLM link step also wraps the small-batch Q4_K projection. Moving `build/libms_lag_rd.so` after linking may break the runtime search path.

## Sanity checks

```sh
build/gufo/gufo --version
build/gufo-rx4/gufo --version
build/laguna/gufo --version
build/llama-qwen/bin/llama-server --version
build/llama-qwen/bin/ggml-rpc-server --help
build/llama-minimax/bin/llama-server --version
```

Check the Gufo extension list, the Vulkan device name and the absence of unresolved libraries. The four application builds were compiled from clean patched source and their programs were started. The table comes from the matching tuning runs. A source build check by itself is insufficient to reproduce any row.

## Optional USB4 transport

[Donnerkeule](../engines/donnerkeule/engine.patch) is for two direct, symmetric connections with routes 1 and 3 on the tested MS-S1 MAX layout. It uses the route as well as the controller UUID. The change is separate from application code. The prep tool checks the driver patch only. It never loads a module or changes kernel security settings. Check the [upstream requirements](https://github.com/gufo-org/donnerkeule/tree/bc3fee1dad2a383a54b16dc75a786392f2c69dfe) against the hardware before considering this option.

Keep the test machines on a trusted network. Keep the HTTP, bootstrap and raw RPC listeners on loopback. Use private keys and model files outside the source tree.
