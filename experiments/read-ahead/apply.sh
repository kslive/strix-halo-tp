#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
# Apply one variant to a prepared tree without staging or committing it.
set -euo pipefail
export LC_ALL=C
unset CDPATH
usage() { echo 'usage: bash apply.sh PREPARED_TREE dense|sliced|gufo|payload|price|laguna-q6|laguna [--check]' >&2; exit 2; }
[[ $# = 2 || ( $# = 3 && $3 = --check ) ]] || usage
[[ -d $1 ]] || usage
base=$(cd -- "$(dirname -- "$0")" && pwd -P)
root=$(cd -- "$1" && pwd -P)
[[ $(git -C "$root" rev-parse --show-toplevel) = "$root" ]] || usage
# Both GLM builds use the deployed Q6_K implementation and a relocatable link.
emit_q6() {
    cat "$base/../glm-q6/rows.patch" "$base/../glm-q6/portable.patch"
}
case "$2" in
    laguna-q6)
        emit_q6 | git -C "$root" apply --whitespace=error --check -
        if [[ $# = 2 ]]; then emit_q6 | git -C "$root" apply --whitespace=error -; fi
        exit 0
        ;;
    dense) patch=prime27.patch; header=strix27.hpp; dest=src/runtime/distributed ;;
    sliced) patch=sliced.patch; header=strix_sliced.hpp; dest=src/families/qwen/kernels ;;
    gufo) patch=hint.patch; header=strix_hint.hpp; dest=src/runtime/distributed ;;
    payload)
        patch=payload.patch; header=strix_payload.hpp; dest=src/runtime/distributed
        cmp "$base/gufo/strix_hint.hpp" "$root/$dest/strix_hint.hpp" || exit 3
        ;;
    price)
        patch=price.patch; header=strix_dflash.hpp; dest=src/families/qwen/qwen4exp_engine
        cmp "$base/gufo/strix_hint.hpp" "$root/src/runtime/distributed/strix_hint.hpp" || exit 3
        cmp "$base/payload/strix_payload.hpp" "$root/src/runtime/distributed/strix_payload.hpp" || exit 3
        ;;
    laguna) patch=kda.patch; header=strix_kda.hpp; dest=src/models/glm53_flash/kernels/rocm ;;
    *) usage ;;
esac
d="$base/$2"
headers=("$header")
if [[ $2 = price ]]; then headers+=(strix_cycle_table.hpp); fi
test -f "$d/$header" && test -s "$d/$patch" && test -d "$root/$dest" || exit 3
[[ $(cd "$root/$dest" && pwd -P) = "$root/$dest" ]] || exit 3
for h in "${headers[@]}"; do
    [[ -s "$d/$h" && ! -e "$root/$dest/$h" && ! -L "$root/$dest/$h" ]] || exit 3
done
variant=$2
emit_patch() {
    if [[ $variant = laguna ]]; then emit_q6; fi
    cat "$d/$patch"
    for h in "${headers[@]}"; do
        target="$dest/$h"
        printf 'diff --git a/%s b/%s\nnew file mode 100644\n' "$target" "$target"
        printf '%s\n' '--- /dev/null' "+++ b/$target"
        printf '@@ -0,0 +1,%d @@\n' "$(wc -l <"$d/$h")"
        sed 's/^/+/' "$d/$h"
    done
}
emit_patch | git -C "$root" apply --whitespace=error --check -
if [[ $# = 2 ]]; then
    emit_patch | git -C "$root" apply --whitespace=error -
    for h in "${headers[@]}"; do cmp "$d/$h" "$root/$dest/$h"; done
fi
