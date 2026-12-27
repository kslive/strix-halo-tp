#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")"
work=$(mktemp -d)
trap 'rm -rf -- "$work"' EXIT
flags=(-std=c++20 -Wall -Wextra -Werror -O2)
case "${1:-}" in
  --sanitizers) flags+=(-g -fsanitize=address,undefined -fno-omit-frame-pointer) ;;
  "") ;;
  *) echo "usage: $0 [--sanitizers]" >&2; exit 2 ;;
esac
"${CXX:-c++}" "${flags[@]}" test_rows.cpp -o "$work/check"
"$work/check"
