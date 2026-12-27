#!/usr/bin/env bash
# Apply only to a new RX4 worktree, as prepared by native/build/prepare.
set -euo pipefail
if [[ $# != 2 || ! -d "$1" ]]; then
    echo "usage: bash apply.sh RX4_DIRECTORY {loader|adaptive|dual|width|stages}" >&2
    exit 2
fi
g=$(cd "$1" && pwd -P)
d=$(cd "$(dirname "$0")" && pwd -P)
runtime=src/models/deepseek41flash/runtime
transport=src/runtime/distributed
patches=("$d/../rdma-ready/policy.patch" "$d/../deepseek-load/rows.patch")
src=("$d/../rdma-ready/strix_ready.hpp" "$d/../deepseek-load/strix_rows.hpp")
dest=("$g/$transport/strix_ready.hpp" "$g/src/runtime/hip/strix_rows.hpp")
case "$2" in
    loader|adaptive) ;;
    dual|width|stages) patches+=("$d/dual.patch") ;;
    *) echo "unknown overlay" >&2; exit 2 ;;
esac
if [[ "$2" == adaptive || "$2" == width || "$2" == stages ]]; then
    patches+=("$d/width.patch")
    src+=("$d/strix_width.hpp")
    dest+=("$g/$runtime/strix_width.hpp")
fi
if [[ "$2" == stages ]]; then
    patches+=("$d/stages.patch")
    src+=("$d/strix_stage.hpp")
    dest+=("$g/$runtime/strix_stage.hpp")
fi
test "$(git -C "$g" rev-parse --show-toplevel)" = "$g"
for i in "${!src[@]}"; do
    test -s "${src[i]}"
    test ! -e "${dest[i]}"
    test ! -L "${dest[i]}"
    test -d "$(dirname "${dest[i]}")"
done
git -C "$g" apply --check "${patches[@]}"
git -C "$g" apply "${patches[@]}"
for i in "${!src[@]}"; do
    cp "${src[i]}" "${dest[i]}"
    cmp "${src[i]}" "${dest[i]}"
done
printf 'Prepared %s overlay\n' "$2"
