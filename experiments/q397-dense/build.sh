#!/usr/bin/env bash
# Build the two utilities against the same source and libraries as the coordinator.
set -euo pipefail
umask 077
here=$(cd -- "$(dirname -- "$0")" && pwd -P)
root=$(cd -- "$here/../.." && pwd -P)
src=$(cd -- "${SRC_DIR:-$root/work/dense}/llama-qwen" && pwd -P)
out=$(cd -- "${BUILD_DIR:-$root/build/dense}" && pwd -P)
lib="$out/llama-qwen/bin"
test -f "$lib/libggml-cpu.so" && test -f "$lib/libllama.so.1" || {
    echo 'Build the coordinator with the loader patch first' >&2
    exit 1
}
grep -q -a 'STRIX_Q397_DENSE' "$lib/libllama.so.1" || { echo "Loader patch missing" >&2; exit 1; }
inc=(-std=c++17 -UNDEBUG -I"$src/ggml/include")
c++ -O3 -march=native -ffp-contract=off -fno-math-errno -fopenmp "${inc[@]}" \
    -Wall -Wextra "$here/convert.cpp" -L"$lib" -lggml-base -lggml -o "$out/dense-convert"
c++ -O2 "${inc[@]}" -I"$src/include" "$here/check.cpp" -L"$lib" \
    -lllama -lggml-base -lggml -o "$out/dense-check"
LD_LIBRARY_PATH="$lib" "$out/dense-convert" check
echo 'Converter checks passed'
