#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
# CPU-only bounds and traversal checks. GPU comparisons are separate.
set -euo pipefail
unset CDPATH
base=$(cd -- "$(dirname -- "$0")" && pwd -P)
temp=$(mktemp -d)
cleanup() {
    for name in dense sliced gufo payload price laguna fit table compare results truncated iq4 cycle27 fit27; do
        if [[ -f $temp/$name ]]; then unlink "$temp/$name"; fi
    done
    rmdir "$temp"
}
trap cleanup EXIT
"${CXX:-c++}" -std=c++20 -O2 -Wall -Wextra -Wpedantic -Werror "$base/dense/cycle27.cpp" -o "$temp/cycle27"
"$temp/cycle27" --check
"$temp/cycle27" --session < "$base/dense/paired.txt" > "$temp/fit27"
cmp "$temp/fit27" "$base/dense/cycle27.txt"
for name in dense sliced gufo payload price laguna; do
    "${CXX:-c++}" -std=c++20 -O2 -Wall -Wextra -Wpedantic -Werror "$base/$name/verify.cpp" -o "$temp/$name"
    "$temp/$name"
done
"${CXX:-c++}" -std=c++20 -O2 -Wall -Wextra -Wpedantic -Werror "$base/price/fit.cpp" -o "$temp/fit"
"$temp/fit" < "$base/price/cycles.txt" > "$temp/table"
cmp "$temp/table" "$base/price/strix_cycle_table.hpp"
if "$temp/fit" </dev/null >/dev/null 2>&1 || printf '1 1 2 300 400 8\n' | "$temp/fit" >/dev/null 2>&1; then
    echo 'invalid input accepted by DFlash cost fitter' >&2
    exit 1
fi

"${CXX:-c++}" -std=c++20 -O2 -Wall -Wextra -Wpedantic -Werror "$base/sliced/compare.cpp" -o "$temp/compare"
"$temp/compare" < "$base/sliced/samples.txt" > "$temp/results"
cmp "$temp/results" "$base/sliced/RESULTS.md"
"$temp/compare" iq4 < "$base/sliced/iq4.txt" > "$temp/iq4"
cmp "$temp/iq4" "$base/sliced/IQ4.md"
sed '2d' "$base/sliced/samples.txt" > "$temp/truncated"
if "$temp/compare" < "$temp/truncated" >/dev/null 2>&1; then
    echo 'incomplete schedule accepted' >&2
    exit 1
fi
