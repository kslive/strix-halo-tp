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
r="$src/runtime"
sum() {
    if command -v sha256sum >/dev/null 2>&1; then sha256sum "$1"; else shasum -a 256 "$1"; fi | cut -c1-64
}
test ! -e "$r/strix_vocab.hpp" && test ! -L "$r/strix_vocab.hpp" || exit 3
bash "$d/../apply.sh" "$root" ahead --agree-preview
test "$(sum "$r/v41_session.cpp")" = 3d8b64b19c0c8fe82f503a36817b7654bd413fc0239cd9d6c33c4d75d37cdafb
test "$(sum "$r/v41_decode.cpp")" = fe142746516a992c75b613e00bbc166404e84d6b70a556350b36ee62d162fa90
test "$(sum "$r/../runner.cpp")" = 49f5968e489b0d6e5cdb3d37865db1310398883a95293bdae03b93bba6128ae5
git -C "$root" apply --unidiff-zero --check "$d/projection.patch"
git -C "$root" apply --unidiff-zero "$d/projection.patch"
cp "$d/strix_vocab.hpp" "$r/"
test "$(sum "$r/v41_session.cpp")" = 56363d232c111ad54d3275909eb5837607cdee3f98a870b12dfeb9895aec0e6c
test "$(sum "$r/v41_decode.cpp")" = b1d78d9197eee227fa84159bf2a25a7d04d22b062df30e5567b0baca3db6c7d3
test "$(sum "$r/strix_vocab.hpp")" = 751bd768391e660996bb52798947c5121353459cff45a0766003f5676c4b1049
