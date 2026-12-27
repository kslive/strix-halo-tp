#!/usr/bin/env bash
# Build the small auxiliary converter against the same ggml as llama-qwen.
set -euo pipefail
umask 077
here=$(cd -- "$(dirname -- "$0")" && pwd -P)
src=$(cd -- "${SRC_DIR:-$here/../work}/llama-qwen" && pwd -P)
build=$(cd -- "${BUILD_DIR:-$here/../build}" && pwd -P)
lib="$build/llama-qwen/bin"
test -f "$lib/libggml-base.so" || { echo "Build llama-qwen first" >&2; exit 1; }
c++ -O3 -std=c++17 -fPIC -shared -Wl,-z,defs \
  -I"$src/ggml/include" "$here/fastconvert.cpp" \
  -L"$lib" -Wl,-rpath,"$lib" -lggml-base -o "$build/fastconvert.so"
