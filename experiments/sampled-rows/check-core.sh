#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
# Run after building the pinned gufo-rx4 tree. Neither test starts a server.
set -euo pipefail
umask 077
if [[ $# != 2 ]]; then
    echo "Usage: bash check-core.sh SOURCE_TREE BUILD_TREE" >&2
    exit 2
fi
root=$(cd -- "$(dirname -- "$0")" && pwd -P)
src=$(cd -- "$1" && pwd -P)
build=$(cd -- "$2" && pwd -P)
test -s "$src/src/families/qwen/qwen4exp_engine/mtp_sampling.hpp"
core="$build/libgufo_core.a"
json="$build/libgufo_json.a"
rust="$build/src/platform/ffi/rust_bundle/cargo/release/libgufo_rust.a"
for dep in "$core" "$json" "$rust"; do
    test -s "$dep" || { echo "Missing library $dep" >&2; exit 1; }
done
icu=(-licui18n -licuuc -licudata)
if [[ -n "${ICU_LIBDIR:-}" ]]; then
    icu=("-L$ICU_LIBDIR" "-Wl,-rpath,$ICU_LIBDIR" "${icu[@]}")
fi
out=$(mktemp -d "${TMPDIR:-/tmp}/verify-sampler.XXXXXXXX")
trap 'rm -f -- "$out/mass" "$out/history"; rmdir -- "$out"' EXIT
for test_name in mass history; do
    "${CXX:-c++}" -std=c++20 -Wall -Wextra -Werror -pedantic-errors -O2 \
        -isystem "$src" -isystem "$src/include" -isystem "$build/include" \
        "$root/sample_$test_name.cpp" "$core" "$json" "$rust" \
        "${icu[@]}" -ldl -lpthread -lm -o "$out/$test_name"
    "$out/$test_name"
done
