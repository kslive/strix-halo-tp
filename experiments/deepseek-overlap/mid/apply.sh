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
test ! -e "$r/strix_mid.hpp" && test ! -L "$r/strix_mid.hpp" || exit 3
bash "$d/../apply.sh" "$root" ahead --agree-preview
test "$(sum "$r/v41_session.cpp")" = 3d8b64b19c0c8fe82f503a36817b7654bd413fc0239cd9d6c33c4d75d37cdafb
test "$(sum "$r/v41_decode.cpp")" = fe142746516a992c75b613e00bbc166404e84d6b70a556350b36ee62d162fa90
test "$(sum "$r/../runner.cpp")" = 49f5968e489b0d6e5cdb3d37865db1310398883a95293bdae03b93bba6128ae5
git -C "$root" apply --unidiff-zero --check "$d/exchange.patch"
git -C "$root" apply --unidiff-zero "$d/exchange.patch"
cp "$d/strix_mid.hpp" "$r/"
test "$(sum "$r/v41_decode.cpp")" = 1f4ec182fb8de10b715d1d070a6dbdc8f90dccbfd85cb3f216fb0fd8fed48065
test "$(sum "$r/strix_mid.hpp")" = c638e8ef08db66c09546f19d294e9a2da7059ed6c5318f639ee698052cae9015
