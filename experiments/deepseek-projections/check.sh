#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
set -euo pipefail
d=$(cd "$(dirname "$0")" && pwd -P)
out=$(mktemp -d)
trap 'rm -rf -- "$out"' EXIT
flags=(-std=c++20 -O3 -Wall -Wextra -Werror -ffast-math -fno-finite-math-only)
case "${1:-}" in
    --sanitizers) flags+=(-g -fsanitize=address,undefined -fno-omit-frame-pointer) ;;
    --hip|--build-hip) test $# = 2 ;;
    "") ;;
    *) echo "usage: bash check.sh [--sanitizers | --hip RX4_DIRECTORY | --build-hip RX4_DIRECTORY]" >&2; exit 2 ;;
esac
"${CXX:-c++}" "${flags[@]}" "$d/check_guard.cpp" -o "$out/check_guard"
"$out/check_guard"
if [[ "${1:-}" != --hip && "${1:-}" != --build-hip ]]; then exit 0; fi
root=$(cd "$2" && pwd -P)
src="$root/src/models/deepseek41flash"
k="$src/kernels/rocm"
test -s "$k/formats.hpp"
rocm=${ROCM_PATH:-/opt/rocm}
hip=("$rocm/llvm/bin/clang++" --rocm-path="$rocm" --offload-arch=gfx1151)
compile=("${hip[@]}" -DDS41_ROCM_BUILD=1 -DENGINE_ENABLE_HIP=1 -DHIPBLASLT_USE_ROCROLLER
    -DUSE_PROF_API=1 -D_GNU_SOURCE -D__HIP_PLATFORM_AMD__=1 -D__HIP_ROCclr__=1
    -I"$root" -I"$root/include" -I"$src" -isystem "$src/runtime" -isystem "$k"
    -isystem "$k/mmq" -DNDEBUG -std=c++20 -fPIC --offload-compress
    -Xarch_host -ffunction-sections -fdata-sections -gz=zlib -O3 -ffast-math
    -fno-finite-math-only -Wno-unused-command-line-argument -iquote "$k" -x hip -Xarch_device -g0 -c)
"${compile[@]}" "$k/ds41_gemv.hip.cpp" -o "$out/dense.o"
"${compile[@]}" "$k/ds41_expert_gemv.hip.cpp" -o "$out/experts.o"
for variant in q8 q6 moe; do
    original=dense
    if [[ "$variant" = moe ]];then original=experts;fi
    "${compile[@]}" "$d/check_$variant.hip.cpp" -o "$out/$variant.o"
    "${hip[@]}" "$out/$variant.o" "$out/$original.o" -L"$rocm/lib" -lamdhip64 -pthread -o "$out/$variant"
done
if [[ "$1" = --hip ]]; then
    export LD_LIBRARY_PATH="$rocm/lib:$rocm/llvm/lib${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}"
    for variant in q8 q6; do
        "$out/$variant" 11 16 37 8
        "$out/$variant" 11 16 91 8
        "$out/$variant" 11 16 107 1
    done
    "$out/moe" 7 6 0
    "$out/moe" 7 6 91
fi
