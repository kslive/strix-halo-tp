# Building the engines

**[Home](../README.md) · [Setup](README.md) · [Models](../MODELS.md) · [Weights](WEIGHTS.md) · [Launch](RUN.md) · [C++ & HIP](../PATCHES.md) · [Results](../RESULTS.md)**

[Requirements](#linux-prerequisites) · [Tools](#build-the-local-tools) · [Current build](#current-accelerated-build) · [A/B test](#compare-two-versions-of-an-engine) · [Checks](#sanity-checks)

The patches target Linux x86-64 on AMD Strix Halo. Use two matching source trees. Initial checks were done on Radeon 8060S with the RADV Vulkan driver, Vulkan 1.4.341, GNU C++ 15.2, a Clang 24 HIP compiler and the gfx1151 target.

For the measured profiles, start with the local tools and choose a [source profile](../PATCHES.md#patch-order-by-model). The [source lock](../engines/lock.json) pins the upstream code. Build the same profile on both hosts.

## Build the local tools

From the repository root, build the [native tools](../native/) once on each Linux host. Install the development packages listed [below](#linux-prerequisites) first. Pass `-DSTRIX_JSON_INCLUDE_DIR=/path/to/include` when `nlohmann/json.hpp` is outside the standard include paths. Keep them in this checkout so they can find the pinned manifests.

~~~bash
cmake -S native -B native/build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build native/build --parallel 4
ctest --test-dir native/build --output-on-failure
~~~

## Choose a path

### Current accelerated build

<!-- verified-preparation -->
**[Prepare the accelerated engines](../experiments/verified-drafts/README.md#prepare-the-accelerated-engines)** with `native/build/prepare --profile ID --out NEW_DIR`. This includes the dependencies and final C++ patch for the measured two-host profile. Use the commands below for the base engines.
<!-- /verified-preparation -->

Run `native/build/prepare --profile ID --check` to verify the local patch inputs without fetching engine sources. For the full preparation, compilation and launch sequence see [Qwen4 on two hosts](README.md) or [all eight profiles](../experiments/verified-drafts/README.md#prepare-the-accelerated-engines). The profile includes its prerequisites. Applying the patches a second time will fail.

### Base engines and earlier experiments

These are starting points for the individual studies. For a matched timing comparison, use [two versions of the same profile](#compare-two-versions-of-an-engine).

| Model | Prepare | Build |
| :-- | :-- | :-- |
| Qwen4 35B, Flash Next Q4 | `native/build/prepare gufo-rx4 muse` | `bash tools/build.sh gufo-rx4` |
| Flash Next Q2 | `native/build/prepare gufo-rx4 muse llama-qwen` | `bash tools/build.sh gufo-rx4` and `bash tools/build.sh llama-qwen` for the converter |
| Qwen4 Uncensored, Qwen3.8 27B, Muse | `native/build/prepare gufo muse` | `bash tools/build.sh gufo` |
| [DeepSeek V4.1 Flash](../models/deepseek-v41-flash/) | [Build the transfer patch](../experiments/deepseek-overlap/#reproduce) | Use `V=combined` and run `bash "$D/combined/apply.sh" "$G"` at the patch step on both hosts. The patch includes the sliced loader. |
| GLM-5.3 Flash | `native/build/prepare gufo muse laguna` | Build Gufo first, then `bash tools/build.sh laguna` |

<details>
<summary>Archived configurations · GLM-5.4, Qwen3.5 397B and MiniMax</summary>

[Measurements and limitations](../ARCHIVE.md)

| Model | Prepare | Build |
| :-- | :-- | :-- |
| [GLM-5.4](../models/glm54-pair/) | `native/build/prepare llama-glm llama-glm-gpu` on A, only `llama-glm-gpu` on B | `bash tools/build.sh llama-glm` on A and `bash tools/build.sh llama-glm-gpu` on B |
| Qwen3.5 397B | `native/build/prepare llama-qwen` | `bash tools/build.sh llama-qwen` |
| MiniMax M3.1 Flash | `native/build/prepare llama-minimax` | `bash tools/build.sh llama-minimax` |
| [MiniMax EXL3 pilot](../engines/strix/) | `native/build/prepare strix strix-trellis` | `bash tools/build-strix.sh` |

</details>

Run preparation once per tree. A nonempty destination stops the checkout. Use `--out` with the preparation tool and set `SRC_DIR` on the build command for an alternate location. Set `JOBS` for parallel compilation and `BUILD_DIR` for an alternate build root. Additional arguments after the engine go to CMake.

## Compare two versions of an engine

Use the same profile on both hosts. Choose two new directories. A keeps the prerequisites that were in use before the first experiment. B includes all patches in the standard profile. Both builds omit the [optional settings for conversation history](../PATCHES.md#conversation-history).

~~~bash
set -eu
profile=deepseek41-q2-pair
prepare=native/build/prepare
"$prepare" --profile "$profile" --before verified-drafts --out "work/$profile-A"
"$prepare" --profile "$profile" --out "work/$profile-B"
~~~

To isolate one change, pass the experiment directory name. For example, use `--before edit-cursor` for A and `--through edit-cursor` for B with DeepSeek. Both use the same earlier patches. B adds the selected patch and its headers. Both exclude later changes. Omit both flags to prepare the current version.

The name must match exactly one patch in the profile. The tool verifies the full set of output files in a temporary directory, undoes later steps and checks the affected files against their state at the selected point. Replace `--out DIR` with `--check` for an offline check of the selection and input files. Use separate `SRC_DIR` and `BUILD_DIR` values for each build.

## Two Gufo transports

The standard build uses three receive windows. The [RX4 overlay](../engines/gufo/rx4.patch) makes the next receive eligible one step earlier. It changes the wire version. Keep the two binaries together in separate build directories and always use the same one on both ranks. A mixed pair will fail the handshake. `native/build/launch` selects the binary from each preset.

Preparation of `gufo-rx4` applies the base Gufo diff first, then the RX4 overlay in a separate checkout. If `work/muse` already exists, omit `muse` from the preparation command. The normal Gufo build is still the prerequisite for Laguna.

## Linux prerequisites

- For the tools, install Git, CMake 3.20+, Ninja, a C++20 compiler, libcurl, OpenSSL and the nlohmann/json headers (tested with 3.12.0). Include development headers for curl and OpenSSL. See individual upstream projects for additional build dependencies.
- Vulkan builds use the Vulkan headers, loader and `glslc`, OpenSSL 3 development files and libibverbs development files. The custom transport uses verbs directly. Keep the upstream `GGML_RPC_RDMA` setting from [build.sh](../tools/build.sh).
- Gufo requires the HIP toolchain, hipBLAS, hipBLASLt, rocWMMA including its internal headers, OpenMP, Rust/Cargo, ICU, Opus, UUID, libibverbs and the upstream dependencies. The pinned Gufo CMake checks for XRT coreutil even on GPU-only runs. Follow the [Gufo build notes at this commit](https://github.com/gufo-org/gufo/tree/b69ed7ec661604c1f813e79c78694ef02f7a9810).
- Laguna also checks the development files for curl, OpenSSL, JPEG, PNG, WebP and zlib. Set `ROCM_PATH` when ROCm is outside `/opt/rocm`. On a host with multiple HIP installations, set `HIP_PATH` to the same prefix. The build and numerical checks put its `include` directory ahead of the system HIP headers with `-isystem`. For split development packages, point `-DROCWMMA_INCLUDE_DIR=` to a directory containing both `rocwmma/rocwmma.hpp` and `rocwmma/internal/accessors.hpp`.
- For Gufo and Laguna, use a matching HIP compiler and runtime. Supply local SDK roots with `-DCMAKE_PREFIX_PATH=` if the installation is not in the default locations.

## Why separate trees

The Qwen 397B and MiniMax Vulkan variants share the same upstream revision. GLM-5.4 uses its own [two-tree build](../models/glm54-pair/#build-the-pair). Their tensor partitions and RPC layouts differ. Never apply the two diffs on top of each other or mix binaries across them.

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
