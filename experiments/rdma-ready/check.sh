#!/usr/bin/env bash
# Standalone checks. Requires C++20. Use --rust to also call the Rust reader.
set -euo pipefail
case "${1:-}" in ""|--rust) ;; *) echo "usage: $0 [--rust]" >&2; exit 2;; esac
cd "$(dirname "$0")"
work=$(mktemp -d)
trap 'rm -rf -- "$work"' EXIT
base=(-std=c++20 -O3 -Wall -Wextra -Werror -pthread)
"${CXX:-c++}" "${base[@]}" test_ready.cpp -o "$work/check"
"$work/check"
if [[ ${1:-} == --rust ]]; then
    "${RUSTC:-rustc}" --edition=2021 --crate-type=lib --emit=obj \
      -C opt-level=3 -C panic=abort -C relocation-model=pic -D warnings \
      ready.rs -o "$work/ready.o"
    "${CXX:-c++}" "${base[@]}" -DSTRIX_RS_BURST=1 test_ready.cpp "$work/ready.o" -o "$work/check-rs"
    "$work/check-rs"
fi
