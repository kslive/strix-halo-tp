#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
set -euo pipefail
umask 077
variant=signs
if [[ "${1:-}" = --iq3 ]]; then variant=iq3; shift; fi
if [[ "${1:-}" = --dispatch && "$variant" = signs ]]; then variant=dispatch; shift; fi
case "${1:-}" in
    --cpu|--sanitizers|--build-hip|--hip) test $# = 3 ;;
    *) echo "usage: bash check.sh [--iq3 | --dispatch] MODE RX4_DIRECTORY NEW_OUTPUT_DIR" >&2; exit 2 ;;
esac
d=$(cd "$(dirname "$0")" && pwd -P)
root=$(cd "$2" && pwd -P)
src="$root/src/models/deepseek41flash"
k="$src/kernels/rocm"
sum() {
    if command -v sha256sum >/dev/null 2>&1; then sha256sum "$1"; else shasum -a 256 "$1"; fi | cut -c1-64
}
test "$(sum "$d/../check_moe.hip.cpp")" = ef7d67a11058dc3f4a4a3a0b76642d8bea42010afacbe252aaa91f4be3cdfd12
test "$(sum "$d/../strix_groups.hpp")" = 9e731f27a090be892e13ff58e9e02a4af697794a2d50385214ec82813f576aa8
case "$variant" in
    signs) scripts=$d; source=check_signs.cpp; expected=ddd52f77015b2c12bfa2be4ae31651e63ecddd3ddafd2a232a23368b828556a6 ;;
    iq3) scripts=$d/iq3; source=check_signs.cpp; expected=95f2554b2183cb4c353c815cf33f87d658f0c938479a6f424498d326fd881f4d ;;
    dispatch) scripts=$d/dispatch; source=check_books.cpp; expected=9c3c377a076e8e749fc774960180341593477b65855daedc8a34319ce8d2f943 ;;
esac
bash "$scripts/prepare.sh" "$root" "$3"
out=$(cd "$3" && pwd -P)
cp "$d/../check_moe.hip.cpp" "$d/../strix_groups.hpp" "$out/"
if [[ "$variant" = signs ]]; then cp "$d/strix_signs.hpp" "$d/strix_access.hpp" "$out/"; fi
if [[ "$variant" = iq3 ]]; then cp "$scripts/strix_iq3.hpp" "$scripts/strix_lut.hpp" "$out/"; fi
(cd "$out" && git apply --unidiff-zero --check "$scripts/check_access.patch" && git apply --unidiff-zero "$scripts/check_access.patch")
test "$(sum "$out/check_moe.hip.cpp")" = "$expected"
flags=(-I"$out" -std=c++20 -O3 -Wall -Wextra -Werror -ffast-math -fno-finite-math-only)
if [[ "$1" = --sanitizers ]]; then flags+=(-g -fsanitize=address,undefined -fno-sanitize-recover=all); fi
"${CXX:-c++}" "${flags[@]}" "$scripts/$source" -o "$out/check_signs"
"$out/check_signs"
if [[ "$1" = --cpu || "$1" = --sanitizers ]]; then exit 0; fi
rocm=${ROCM_PATH:-/opt/rocm}
hip=("$rocm/llvm/bin/clang++" --rocm-path="$rocm" --offload-arch=gfx1151)
compile=("${hip[@]}" -DDS41_ROCM_BUILD=1 -DENGINE_ENABLE_HIP=1 -DHIPBLASLT_USE_ROCROLLER
    -DUSE_PROF_API=1 -D_GNU_SOURCE -D__HIP_PLATFORM_AMD__=1 -D__HIP_ROCclr__=1
    -I"$root" -I"$root/include" -I"$src" -isystem "$src/runtime" -isystem "$k"
    -isystem "$k/mmq" -DNDEBUG -std=c++20 -fPIC --offload-compress
    -Xarch_host -ffunction-sections -fdata-sections -gz=zlib -O3 -ffast-math
    -fno-finite-math-only -Wno-unused-command-line-argument -iquote "$k" -x hip -Xarch_device -g0 -c)
"${compile[@]}" "$k/ds41_expert_gemv.hip.cpp" -o "$out/experts.o"
"${compile[@]}" "$out/check_moe.hip.cpp" -o "$out/check.o"
objects=("$out/check.o" "$out/experts.o")
passes=12
loops=6
if [[ "$variant" = dispatch ]]; then
    "${compile[@]}" "$out/strix_books.hip.cpp" -o "$out/dispatch.o"
    objects+=("$out/dispatch.o")
    passes=0
    loops=1
fi
"${hip[@]}" "${objects[@]}" -L"$rocm/lib" -lamdhip64 -pthread -o "$out/check_access"
if [[ "$1" = --hip ]]; then
    for seed in 0 104729; do
        "$out/check_access" "$passes" "$loops" "$seed" | tee "$out/access-$seed.tsv"
    done
fi
