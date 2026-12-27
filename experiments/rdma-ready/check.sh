#!/usr/bin/env bash
# Standalone checks for the C++20 polling loop.
set -euo pipefail
if (( $# )); then echo "usage: $0" >&2; exit 2; fi
cd "$(dirname "$0")"
work=$(mktemp -d)
trap 'rm -rf -- "$work"' EXIT
base=(-std=c++20 -O3 -Wall -Wextra -Werror -pthread)
"${CXX:-c++}" "${base[@]}" test_ready.cpp -o "$work/check"
"$work/check"
