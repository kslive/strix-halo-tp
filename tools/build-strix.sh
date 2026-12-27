#!/usr/bin/env bash
# The paired GPU transfer probe uses a separate, optional source overlay.
set -euo pipefail
umask 077
root=$(cd -- "$(dirname -- "$0")/.." && pwd -P)
src=${SRC_DIR:-"$root/work"}
out=${BUILD_DIR:-"$root/build"}
jobs=${JOBS:-4}
[[ $jobs =~ ^[1-9][0-9]*$ ]] || { echo "Invalid JOBS" >&2; exit 2; }
src=$(cd -- "$src" && pwd -P)
S="$src/strix"
T="$src/strix-trellis"
TB="$T/build-qualification-v03"
SB="$out/strix"
R=${ROCM_PATH:-/opt/rocm}
export ROCM_PATH="$R" HIP_PATH="${HIP_PATH:-$R}"
export PATH="$R/bin:$PATH"
targets=(strix-dist-tcp-probe strix-minimax-serve strix-minimax-rank)
if [[ ${1:-} == --gpu-probe ]]; then
    targets=(strix-dist-gpu-probe)
    shift
fi
(
    cd "$src"
    if [[ ${targets[0]} == strix-dist-gpu-probe ]]; then
        sha256sum -c <<'CHECKSUMS'
6d962e4f7da623c1694d1f174278d710d7a5f9c1a52cde8ab5a3b59aba1124bf  strix/src/strix_control_ring.hpp
8d3ba7eae52a4bd8ff3fb2de7bde7e4f7806873cee026b66d438b865b3ebe36d  strix/src/dist_rdma.cpp
CHECKSUMS
    else
        sha256sum -c <<'CHECKSUMS'
efa22d21bad6b0badebc862112fa84dce00a28342698469ba360e829afbf03dc  strix/src/dist_rdma.cpp
CHECKSUMS
        test ! -e strix/src/strix_control_ring.hpp
    fi
    sha256sum -c <<'CHECKSUMS'
6c60d56d924c0912bf8e0199385bb379b74c26a21748dfb1523a77b23fe48f22  strix/src/dist_communicator.cpp
6421f83be0f21bc732e1c2954a2f34cf1a8fae24306e07514af7eb13af81da9a  strix/src/core/hip_pair_topk.hpp
5f9ea680c4d209a5acb1aeb40553c9ea0a6b833be4d71d5791512004b1316082  strix-trellis/src/trellis_wmma_tile.hpp
3fd528aa0b3284d1950bbc17d8a39c50777910b1750c070642ee70becd2a7bb5  strix-trellis/src/wmma_tiled.hip
CHECKSUMS
)
common=(-G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_PREFIX_PATH="$R"
        -DCMAKE_HIP_COMPILER="$R/llvm/bin/clang++" -DCMAKE_HIP_COMPILER_ROCM_ROOT="$R"
        -DCMAKE_HIP_FLAGS="--rocm-path=$R" -DCMAKE_HIP_ARCHITECTURES=gfx1151
        -DCMAKE_POSITION_INDEPENDENT_CODE=ON -DCMAKE_EXPORT_COMPILE_COMMANDS=ON)
cmake -S "$T" -B "$TB" "${common[@]}" \
    -DSTRIX_TRELLIS_ENABLE_HIP=ON -DSTRIX_TRELLIS_BUILD_TESTING=OFF
cmake --build "$TB" --target strix_trellis -j "$jobs"
test -s "$TB/libstrix_trellis.a"
cmake -S "$S" -B "$SB" "${common[@]}" \
    -DBUILD_TESTING=OFF -DSTRIX_ENABLE_HIP_RUNTIME=ON -DSTRIX_USE_OPENSSL_SHA256=OFF \
    -DSTRIX_FAMILY_MINIMAX=ON -DSTRIX_MINIMAX_TRELLIS_DIR="$T" \
    -DSTRIX_FAMILY_GLM5=ON -DSTRIX_GLM5_TRELLIS_DIR="$T" \
    -DSTRIX_USE_RDMA_TRANSPORT=ON -DSTRIX_FAMILY_DEEPSEEK41=OFF \
    -DSTRIX_FAMILY_QWEN35=OFF -DSTRIX_ENABLE_EXPERIMENTAL_Q4K_A8_RUNTIME=ON "$@"
for key in STRIX_INFINIBAND_INCLUDE_DIR STRIX_IBVERBS_LIBRARY; do
    if ! grep -Eq "^$key:[A-Z]+=/" "$SB/CMakeCache.txt"; then
        echo "Install the libibverbs development files and reconfigure" >&2
        exit 1
    fi
done
cmake --build "$SB" -j "$jobs" --target "${targets[@]}"
for name in "${targets[@]}"; do
    test -x "$SB/$name"
    sha256sum "$SB/$name"
done
