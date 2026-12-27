#!/usr/bin/env bash
set -euo pipefail
d=$(cd "$(dirname "$0")" && pwd -P)
work=$(mktemp -d)
trap 'rm -rf -- "$work"' EXIT
cxx="${CXX:-c++}"
flags=(-std=c++20 -O2 -Wall -Wextra -Werror)
case "${1:-}" in
    --sanitizers) flags+=(-g -fsanitize=address,undefined -fno-omit-frame-pointer) ;;
    --hip|--build-hip) test $# = 2 ;;
    "") ;;
    *) echo "usage: bash check.sh [--sanitizers | --hip RX4_DIRECTORY | --build-hip RX4_DIRECTORY]" >&2; exit 2 ;;
esac
"$cxx" "${flags[@]}" "$d/check_width.cpp" -o "$work/check_width"
"$work/check_width"
if [[ "${1:-}" != --hip && "${1:-}" != --build-hip ]]; then exit 0; fi
g=$(cd "$2" && pwd -P)
rocm=${ROCM_PATH:-/opt/rocm}
source_file="$g/src/runtime/distributed/tp_exchange_kernels.hip.cpp"
grep -q 'MsJoinPair' "$source_file"
"$rocm/llvm/bin/clang++" --rocm-path="$rocm" --offload-arch=gfx1151 \
    -DUSE_PROF_API=1 -D__HIP_PLATFORM_AMD__=1 -D__HIP_ROCclr__=1 -I"$g" -I"$g/include" \
    -DNDEBUG -std=c++20 -fPIC --offload-compress -Xarch_host -ffunction-sections \
    -fdata-sections -gz=zlib -O3 -ffast-math -fno-finite-math-only \
    -Wno-unused-command-line-argument -x hip -c "$source_file" -Xarch_device -g0 -o "$work/exchange.o"
"$cxx" "${flags[@]}" -D__HIP_PLATFORM_AMD__=1 -isystem "$rocm/include" -I"$g" -I"$g/include" \
    "$d/check_join.cpp" "$work/exchange.o" -L"$rocm/lib" -lamdhip64 -pthread -o "$work/check_join"
if [[ "$1" == --hip ]]; then
    LD_LIBRARY_PATH="$rocm/lib:$rocm/llvm/lib${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}" "$work/check_join"
fi
