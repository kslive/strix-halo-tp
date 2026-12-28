#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
# Start from a clean RX4 tree. The baseline uses 8 MiB read-ahead and
# the first-token agreement check. The new selector defaults to off.
set -euo pipefail
umask 077
test "$#" = 1 || { echo "usage: bash apply.sh RX4_DIRECTORY" >&2; exit 2; }
d=$(cd "$(dirname "$0")" && pwd -P)
root=$(cd "$1" && pwd -P)
src="$root/src/models/deepseek41flash"
out="$src/kernels/rocm/strix_books"
r="$src/runtime"
sum() {
    if command -v sha256sum >/dev/null 2>&1; then sha256sum "$1"; else shasum -a 256 "$1"; fi | cut -c1-64
}
for f in "$out" "$r/strix_books.hpp" "$r/strix_choices.hpp"; do test ! -e "$f" && test ! -L "$f"; done
test "$(sum "$src/extension.cmake")" = 9445511bbc9c323e19e54af8b8c2e26e59cc104263f6567182720c8c13c337a1
bash "$d/../../../deepseek-overlap/apply.sh" "$root" ahead --agree-preview
test "$(sum "$r/v41_decode.cpp")" = fe142746516a992c75b613e00bbc166404e84d6b70a556350b36ee62d162fa90
test "$(sum "$src/runner.cpp")" = 49f5968e489b0d6e5cdb3d37865db1310398883a95293bdae03b93bba6128ae5
git -C "$root" apply --unidiff-zero --check "$d/decoder.patch"
bash "$d/prepare.sh" "$root" "$out"
git -C "$root" apply --unidiff-zero "$d/decoder.patch"
test "$(sum "$r/v41_decode.cpp")" = e65328bca0ed3fd4a3b2615f321d48d0059bbba447018dd4470f0b1e9ced27e2
cp "$out/strix_books.hpp" "$out/strix_choices.hpp" "$r/"
test "$(grep -c 'kernels/rocm/strix_books/strix_books.hip.cpp' "$src/extension.cmake")" = 1
