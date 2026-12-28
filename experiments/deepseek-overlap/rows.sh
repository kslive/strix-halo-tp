#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
set -euo pipefail
if [[ $# != 2 || ! -d "$1" || ! -d "$2" ]]; then
    echo "usage: bash rows.sh DEEPSEEK_ROCM_DIRECTORY OUTPUT_DIRECTORY" >&2
    exit 2
fi
kernel="$1/ds41_v41.hip.cpp"
out="$2/strix_rows.inc"
control="$2/strix_reference.inc"
test ! -e "$out" && test ! -L "$out" || exit 3
test ! -e "$control" && test ! -L "$control" || exit 3
sum() {
    if command -v sha256sum >/dev/null 2>&1; then sha256sum "$1"; else shasum -a 256 "$1"; fi | cut -c1-64
}
test "$(sum "$kernel")" = e50c21a77a6a937a858598d7cbfe0ddd121ceba1e71a5e3d904c7cf871d2bba3
test "$(sum "$1/ds41_v41.h")" = 6c3ec5842b451cfd8c03e28328ce75d40b56d1a8fc8b2f84353e73eb4e7472b5
set -C
# Work only with the verified checkout. Keep the upstream kernels and
# host entry intact for the per-row reference in the differential test.
sed -n '1484,1779p;4549,4570p' "$kernel" > "$control"
sed -n '1484,1779p' "$kernel" | sed 's/^__global__ void __launch_bounds__(kSampleThreads)$/__device__ __forceinline__ void/' > "$out"
test "$(grep -c '^__device__ __forceinline__ void$' "$out")" = 3
test "$(grep -c '^__global__ void __launch_bounds__' "$control")" = 3
