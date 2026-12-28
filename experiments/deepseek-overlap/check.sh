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
"${CXX:-c++}" "${flags[@]}" -UNDEBUG "$d/large/check_ahead.cpp" -o "$out/check_large"
"$out/check_large"
for v in ahead overlap split draw mass; do
    "${CXX:-c++}" "${flags[@]}" -UNDEBUG -pthread "$d/check_$v.cpp" -o "$out/check_$v"
    "$out/check_$v"
done
if [[ "${1:-}" != --hip && "${1:-}" != --build-hip ]]; then exit 0; fi
root=$(cd "$2" && pwd -P)
src="$root/src/models/deepseek41flash"
k="$src/kernels/rocm"
test -s "$k/ds41_gemv.hip.cpp"
rocm=${ROCM_PATH:-/opt/rocm}
hip=("$rocm/llvm/bin/clang++" --rocm-path="$rocm" --offload-arch=gfx1151)
compile=("${hip[@]}" -DDS41_ROCM_BUILD=1 -DENGINE_ENABLE_HIP=1 -DHIPBLASLT_USE_ROCROLLER
    -DUSE_PROF_API=1 -D_GNU_SOURCE -D__HIP_PLATFORM_AMD__=1 -D__HIP_ROCclr__=1
    -I"$root" -I"$root/include" -I"$src" -isystem "$src/runtime" -isystem "$k"
    -isystem "$k/mmq" -DNDEBUG -std=c++20 -fPIC --offload-compress
    -Xarch_host -ffunction-sections -fdata-sections -gz=zlib -O3 -ffast-math
    -fno-finite-math-only -Wno-unused-command-line-argument -iquote "$k" -x hip -Xarch_device -g0 -c)
if [[ -f "$k/strix_batch.hip.cpp" ]]; then
    cmp "$k/strix_batch.hip.cpp" "$d/strix_batch.hip.cpp"
    cmp "$k/strix_batch.hpp" "$d/strix_batch.hpp"
    cmp "$src/runtime/strix_resident.hpp" "$d/strix_resident.hpp"
    bash "$d/rows.sh" "$k" "$out"
    cmp "$k/strix_rows.inc" "$out/strix_rows.inc"
    cmp "$k/strix_reference.inc" "$out/strix_reference.inc"
    "${CXX:-c++}" "${flags[@]}" -UNDEBUG -isystem "$rocm/include" -D__HIP_PLATFORM_AMD__=1 \
        -iquote "$k" "$d/check_resident.cpp" -o "$out/check_resident"
    "$out/check_resident"
    "${compile[@]}" "$k/strix_batch.hip.cpp" -o "$out/batch.o"
    "${compile[@]}" "$d/check_batch.hip.cpp" -o "$out/check.o"
    "${hip[@]}" "$out/check.o" "$out/batch.o" -L"$rocm/lib" -lamdhip64 -pthread -o "$out/check"
else
    cmp "$k/strix_overlap.hip.cpp" "$d/strix_overlap.hip.cpp"
    cmp "$k/strix_overlap.hpp" "$d/strix_overlap.hpp"
    "${compile[@]}" "$k/ds41_gemv.hip.cpp" -o "$out/dense.o"
    "${compile[@]}" "$d/check_overlap.hip.cpp" -o "$out/check.o"
    "${hip[@]}" "$out/check.o" "$out/dense.o" -L"$rocm/lib" -lamdhip64 -pthread -o "$out/check"
fi
if [[ "$1" = --hip ]]; then
    export LD_LIBRARY_PATH="$rocm/lib:$rocm/llvm/lib${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}"
    "$out/check"
fi
