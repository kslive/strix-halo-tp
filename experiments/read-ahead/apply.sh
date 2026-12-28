#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
# Apply one variant to a prepared tree without staging or committing it.
set -euo pipefail
export LC_ALL=C
unset CDPATH
usage() { echo 'usage: bash apply.sh PREPARED_TREE dense|gufo|payload|laguna [--check]' >&2; exit 2; }
[[ $# = 2 || ( $# = 3 && $3 = --check ) ]] || usage
[[ -d $1 ]] || usage
base=$(cd -- "$(dirname -- "$0")" && pwd -P)
root=$(cd -- "$1" && pwd -P)
[[ $(git -C "$root" rev-parse --show-toplevel) = "$root" ]] || usage
case "$2" in
    dense) patch=prime27.patch; header=strix27.hpp; dest=src/runtime/distributed ;;
    gufo) patch=hint.patch; header=strix_hint.hpp; dest=src/runtime/distributed ;;
    payload)
        patch=payload.patch; header=strix_payload.hpp; dest=src/runtime/distributed
        cmp "$base/gufo/strix_hint.hpp" "$root/$dest/strix_hint.hpp" || exit 3
        ;;
    laguna) patch=kda.patch; header=strix_kda.hpp; dest=src/models/glm53_flash/kernels/rocm ;;
    *) usage ;;
esac
d="$base/$2"
target="$dest/$header"
test -f "$d/$header" && test -s "$d/$patch" && test -d "$root/$dest" || exit 3
[[ $(cd "$root/$dest" && pwd -P) = "$root/$dest" ]] || exit 3
[[ ! -e "$root/$target" && ! -L "$root/$target" ]] || exit 3
emit_patch() {
    cat "$d/$patch"
    printf 'diff --git a/%s b/%s\nnew file mode 100644\n' "$target" "$target"
    printf '%s\n' '--- /dev/null' "+++ b/$target"
    printf '@@ -0,0 +1,%d @@\n' "$(wc -l <"$d/$header")"
    sed 's/^/+/' "$d/$header"
}
emit_patch | git -C "$root" apply --whitespace=error --check -
if [[ $# = 2 ]]; then
    emit_patch | git -C "$root" apply --whitespace=error -
    cmp "$d/$header" "$root/$target"
fi
