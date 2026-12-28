#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
# CPU-only bounds and traversal checks. GPU comparisons are separate.
set -euo pipefail
unset CDPATH
base=$(cd -- "$(dirname -- "$0")" && pwd -P)
temp=$(mktemp -d)
cleanup() {
    for name in dense gufo payload laguna; do
        if [[ -f $temp/$name ]]; then unlink "$temp/$name"; fi
    done
    rmdir "$temp"
}
trap cleanup EXIT
for name in dense gufo payload laguna; do
    "${CXX:-c++}" -std=c++20 -O2 -Wall -Wextra -Wpedantic -Werror "$base/$name/verify.cpp" -o "$temp/$name"
    "$temp/$name"
done
