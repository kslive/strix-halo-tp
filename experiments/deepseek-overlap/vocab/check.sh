#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
set -euo pipefail
umask 077
usage() {
    echo 'usage: bash check.sh --cpu|--sanitizers|--gpu GUFO_SOURCE GUFO_BUILD' >&2
    exit 2
}
d=$(cd "$(dirname "$0")" && pwd -P)
tmp=$(mktemp -d)
cleanup_vocab_check() {
    for name in check check-gpu; do
        if test -f "$tmp/$name"; then unlink "$tmp/$name"; fi
    done
    rmdir "$tmp"
}
trap cleanup_vocab_check EXIT
case ${1:-} in
    --cpu|--sanitizers)
        test "$#" -eq 1 || usage
        opts=(-O3)
        if [[ $1 = --sanitizers ]]; then
            opts=(-O1 -fsanitize=address,undefined -fno-sanitize-recover=all -fno-omit-frame-pointer)
        fi
        "${CXX:-c++}" -std=c++20 -pthread -Wall -Wextra -Wpedantic -Werror \
            "${opts[@]}" "$d/check_vocab.cpp" -o "$tmp/check"
        "$tmp/check"
        ;;
    --gpu)
        test "$#" -eq 3 || usage
        k=$(cd "$2/src/models/deepseek41flash/kernels/rocm" && pwd -P)
        b=$(cd "$3" && pwd -P)
        objs=()
        for name in ds41_gemv ds41_v41; do
            f=$(find "$b" -type f -name "$name.hip.cpp.o")
            test -n "$f" && test -f "$f" || { echo "need one $name.hip.cpp.o" >&2; exit 1; }
            objs+=("$f")
        done
        "${HIPCXX:-hipcc}" -std=c++20 -O3 --offload-arch=gfx1151 \
            -I"$k" "$d/check_vocab.hip.cpp" "${objs[@]}" -o "$tmp/check-gpu"
        "$tmp/check-gpu"
        ;;
    *) usage ;;
esac
