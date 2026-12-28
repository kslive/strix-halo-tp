#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
# Apply to a newly prepared RX4 tree. No downloads or build commands.
set -euo pipefail
if [[ ( $# != 2 && $# != 3 ) || ( $# == 3 && "$3" != --defer-preview && "$3" != --agree-preview ) || ! -d "$1" || ( "$2" != ahead && "$2" != overlap && "$2" != split && "$2" != large && "$2" != draw && "$2" != batch && "$2" != mass ) ]]; then
    echo "usage: bash apply.sh RX4_DIRECTORY ahead|overlap|split|large|draw|mass|batch [--defer-preview|--agree-preview]" >&2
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
if [[ $# == 3 ]]; then
    test -f "$src/runner.cpp" && test ! -L "$src/runner.cpp" || exit 3
    test "$(sum "$src/runner.cpp")" = 5cfe617cd8db6812ed123e7deff5a1304da10ace78a9ec4e5eb245cf3d8270b0
    preview=preview
    runner=dc300ecb0f8e46fbaf962c1e6ec4cf3d32c8443147e83b082f3848187ef9c137
    if [[ $3 == --agree-preview ]];then
        preview=agree
        runner=49f5968e489b0d6e5cdb3d37865db1310398883a95293bdae03b93bba6128ae5
    fi
    git -C "$root" apply --check "$d/$preview.patch"
fi
variant=$2
headers=$d
if [[ $variant = mass || $variant = batch ]]; then
    variant=ahead
    if [[ $2 = mass ]]; then
        files=(strix_mass.hpp)
    else
        files=(strix_resident.hpp strix_batch.hpp)
        for f in strix_rows.inc strix_reference.inc strix_batch.hip.cpp strix_batch.hpp; do
            test ! -e "$k/$f"; test ! -L "$k/$f"
        done
        test -s "$d/strix_batch.hip.cpp"
        test -s "$d/rows.sh"
    fi
    for f in "${files[@]}"; do
        test -s "$d/$f"
        test ! -e "$r/$f"; test ! -L "$r/$f"
    done
    test -s "$d/$2.patch"
fi
if [[ $variant = large ]]; then
    variant=ahead
    headers=$d/large
    test "$(sum "$headers/strix_ahead.hpp")" = cc9dceae356d7b6542840d807e8bee2230252a2fe7fc57748ba6de5c68469539
fi
header=strix_$variant.hpp
test -s "$headers/$header"
test ! -e "$r/$header"; test ! -L "$r/$header"
if [[ $variant = overlap ]]; then
    for f in "$header" strix_overlap.hip.cpp; do
        test -s "$d/$f"
        test ! -e "$k/$f"; test ! -L "$k/$f"
    done
    final=12ff2727053fd9fef36cbc9c5c3a6cadf5af31cd5e5d4e24d2295a7985032c13
elif [[ $variant = draw ]]; then
    final=29c08fd786f4a7ed8d08da95d55c87adef1b9e2812eed83a70071ff1e92a22e2
elif [[ $variant = split ]]; then
    final=6d86540d5ebcf86800a6048158ce9f5b8bc35bbc7d900071870ee894d0350b8e
else
    test -s "$root/src/families/qwen/qwen4exp_engine/rocm/kernels.hpp"
    final=fe142746516a992c75b613e00bbc166404e84d6b70a556350b36ee62d162fa90
fi
if [[ $variant != split && $variant != draw ]]; then git -C "$root" apply --check "$d/$variant.patch"; fi
bash "$d/../deepseek-pair/apply.sh" "$root" adaptive
test "$(sum "$r/v41_session.cpp")" = 3d8b64b19c0c8fe82f503a36817b7654bd413fc0239cd9d6c33c4d75d37cdafb
git -C "$root" apply --check "$d/$variant.patch"
git -C "$root" apply "$d/$variant.patch"
test "$(sum "$r/v41_decode.cpp")" = "$final"
if [[ $variant = draw ]]; then
    test "$(sum "$r/v41_session.cpp")" = 495f035ff4777c7de63288f9821f8ae3b7c39aec00b4e6195132c975cc6144d3
elif [[ $variant = split ]]; then
    test "$(sum "$r/v41_session.cpp")" = be1f489beb2803d5225d8cedbf6beda7a170a8b690c0d65d1b39a9dfb83b6864
fi
cp "$headers/$header" "$r/$header"; cmp "$headers/$header" "$r/$header"
if [[ $variant = overlap ]]; then
    for f in "$header" strix_overlap.hip.cpp; do
        cp "$d/$f" "$k/$f"; cmp "$d/$f" "$k/$f"
    done
fi
if [[ $2 = mass || $2 = batch ]]; then
    git -C "$root" apply --check "$d/$2.patch"
    git -C "$root" apply "$d/$2.patch"
    for f in "${files[@]}"; do
        cp "$d/$f" "$r/$f"; cmp "$d/$f" "$r/$f"
    done
    if [[ $2 = batch ]]; then
        test "$(sum "$r/v41_session.cpp")" = d72476690dbc93f073abcefd7fa6cc198ca05ae7786187c87ab0a559c79a5abe
        test "$(sum "$r/v41_decode.cpp")" = 6d90739a00e51c467cfb465c098b298b00fe30188b14e82322c5d975f0c8be74
        bash "$d/rows.sh" "$k" "$k"
        for f in strix_batch.hpp strix_batch.hip.cpp; do
            cp "$d/$f" "$k/$f"; cmp "$d/$f" "$k/$f"
        done
    else
        test "$(sum "$r/v41_session.cpp")" = 4b9187c98516a11b495db9a780c93cc0cab74bbddae14f9192e5b056a6c6598c
    fi
fi
if [[ $# == 3 ]]; then
    git -C "$root" apply "$d/$preview.patch"
    test "$(sum "$src/runner.cpp")" = "$runner"
    echo "Prepared first-token policy $3"
fi
echo "Prepared adaptive draft selection with $2"
