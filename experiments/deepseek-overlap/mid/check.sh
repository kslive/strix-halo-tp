#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
set -euo pipefail
umask 077
usage() {
    echo 'usage: bash check.sh --cpu|--sanitizers' >&2
    exit 2
}
d=$(cd "$(dirname "$0")" && pwd -P)
tmp=$(mktemp -d)
cleanup_mid_check() {
    for name in check; do
        if test -f "$tmp/$name"; then unlink "$tmp/$name"; fi
    done
    rmdir "$tmp"
}
trap cleanup_mid_check EXIT
case ${1:-} in
    --cpu|--sanitizers)
        test "$#" -eq 1 || usage
        opts=(-O3)
        if [[ $1 = --sanitizers ]]; then
            opts=(-O1 -fsanitize=address,undefined -fno-sanitize-recover=all -fno-omit-frame-pointer)
        fi
        "${CXX:-c++}" -std=c++20 -pthread -Wall -Wextra -Wpedantic -Werror \
            "${opts[@]}" -I"$d/.." "$d/check_mid.cpp" -o "$tmp/check"
        "$tmp/check"
        ;;
    *) usage ;;
esac
