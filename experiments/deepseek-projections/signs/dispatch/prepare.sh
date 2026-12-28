#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
# Generate the two distinct readers in disjoint include directories.
set -euo pipefail
umask 077
test "$#" = 2 || { echo "usage: bash prepare.sh RX4_DIRECTORY NEW_OUTPUT_DIR" >&2; exit 2; }
d=$(cd "$(dirname "$0")" && pwd -P)
root=$(cd "$1" && pwd -P)
mkdir -- "$2"
out=$(cd "$2" && pwd -P)
bash "$d/../prepare.sh" "$root" "$out/signs"
bash "$d/../iq3/prepare.sh" "$root" "$out/grid"
cmp "$out/signs/formats.hpp" "$out/grid/formats.hpp"
cp "$out/signs/formats.hpp" "$out/"
cp "$d/../strix_signs.hpp" "$d/../strix_access.hpp" "$out/signs/"
cp "$d/../iq3/strix_iq3.hpp" "$d/../iq3/strix_lut.hpp" "$out/grid/"
cp "$d/strix_books.hpp" "$d/strix_choices.hpp" "$d/strix_books.hip.cpp" "$out/"
