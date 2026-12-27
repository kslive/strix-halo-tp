#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
# Apply to a newly prepared RX4 tree. No downloads or build commands.
set -euo pipefail
if [[ $# != 1 || ! -d "$1" ]]; then
    echo "usage: bash apply.sh RX4_DIRECTORY" >&2
    exit 2
fi
root=$(cd "$1" && pwd -P)
d=$(cd "$(dirname "$0")" && pwd -P)
src="$root/src/models/deepseek41flash"
k="$src/kernels/rocm"
r="$src/runtime"
test "$(git -C "$root" rev-parse --show-toplevel)" = "$root"
sum() {
    if command -v sha256sum >/dev/null 2>&1; then sha256sum "$1"; else shasum -a 256 "$1"; fi | cut -c1-64
}
test "$(sum "$src/extension.cmake")" = 9445511bbc9c323e19e54af8b8c2e26e59cc104263f6567182720c8c13c337a1
test "$(sum "$r/v41_decode.cpp")" = 29c08fd786f4a7ed8d08da95d55c87adef1b9e2812eed83a70071ff1e92a22e2
test "$(sum "$k/ds41_expert_gemv.hip.cpp")" = 31fa59ea95c8b1cd6ded5cc9a9c2ec1c53fb33b64ec646127da3d0e5c8e82787
test "$(sum "$k/ds41_gemv.hip.cpp")" = 3a10bd05221ae3cb07707e750f21a14f33404fee7008aceebc04eeb7e59a0fcf
hip=(strix_guard.hpp strix_schedule.hpp strix_grouped.hip.cpp strix_moe.hpp strix_q8.hpp strix_dense.hip.cpp)
host=(strix_projection.hpp strix_guard.hpp strix_schedule.hpp)
for f in "${hip[@]}" "${host[@]}"; do test -s "$d/$f"; done
for f in "${hip[@]}" formats.hpp; do test ! -e "$k/$f"; test ! -L "$k/$f"; done
for f in "${host[@]}"; do test ! -e "$r/$f"; test ! -L "$r/$f"; done
# First establish the precise preimage used by projections.patch.
bash "$d/../deepseek-pair/apply.sh" "$root" stages
test "$(sum "$r/v41_decode.cpp")" = 2461f476fe16361bead56e4fb11aeabd10cb6e6df87adb37982552106af1e2dd
git -C "$root" apply --check "$d/projections.patch"
git -C "$root" apply "$d/projections.patch"
test "$(sum "$r/v41_decode.cpp")" = 5eae53782b36663925aba832f55f787b349b70dc5d134c00d87a734c849739f5
for f in "${hip[@]}"; do cp "$d/$f" "$k/$f"; cmp "$d/$f" "$k/$f"; done
for f in "${host[@]}"; do cp "$d/$f" "$r/$f"; cmp "$d/$f" "$r/$f"; done
# Only copy the original format readers and plan constants inside this
# checkout. This range is specific to the source hash checked above.
(
    set -C
    f="$k/ds41_expert_gemv.hip.cpp"
    { head -n 1173 "$f"; sed -n '1350,1352p' "$f"; echo '}'; } > "$k/formats.hpp"
)
echo "Prepared projection tests and TP2 schedules"
