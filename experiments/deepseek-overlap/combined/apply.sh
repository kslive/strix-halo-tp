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
test ! -e "$r/strix_split.hpp" && test ! -L "$r/strix_split.hpp" || exit 3
bash "$d/../apply.sh" "$root" ahead --agree-preview
test "$(sum "$r/v41_session.cpp")" = 3d8b64b19c0c8fe82f503a36817b7654bd413fc0239cd9d6c33c4d75d37cdafb
test "$(sum "$r/v41_decode.cpp")" = fe142746516a992c75b613e00bbc166404e84d6b70a556350b36ee62d162fa90
test "$(sum "$r/../runner.cpp")" = 49f5968e489b0d6e5cdb3d37865db1310398883a95293bdae03b93bba6128ae5
session=src/models/deepseek41flash/runtime/v41_session.cpp
git -C "$root" apply --include="$session" --check "$d/../split.patch"
git -C "$root" apply --check "$d/combined.patch"
git -C "$root" apply --include="$session" "$d/../split.patch"
git -C "$root" apply "$d/combined.patch"
cp "$d/../strix_split.hpp" "$r/"
test "$(sum "$r/v41_session.cpp")" = be1f489beb2803d5225d8cedbf6beda7a170a8b690c0d65d1b39a9dfb83b6864
test "$(sum "$r/v41_decode.cpp")" = eb118b53a1df39f59b673b0dae75dee50c9e0cbb7aa376c62e83031cd7b34da9
test "$(sum "$r/strix_split.hpp")" = d0f410beef87b49f168bd09538ac6345a3ad637c78ee1ffb5ca3ccef5c7ad3fa
test "$(sum "$r/strix_ahead.hpp")" = ddc5df5dd2bbbc25520fc21ef487d7e1ae71c534b4def910bcb5ba114572b8b1
