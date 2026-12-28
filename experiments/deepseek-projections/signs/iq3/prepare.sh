#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
# Create local fragments only from the two validated upstream files.
set -euo pipefail
test "$#" = 2 || { echo "usage: bash prepare.sh RX4_DIRECTORY NEW_OUTPUT_DIR" >&2; exit 2; }
k=$(cd "$1/src/models/deepseek41flash/kernels/rocm" && pwd -P)
f="$k/ds41_expert_gemv.hip.cpp"
h="$k/mmq/ggml-common.h"
sum() {
    if command -v sha256sum >/dev/null 2>&1; then sha256sum "$1"; else shasum -a 256 "$1"; fi | cut -c1-64
}
test "$(sum "$f")" = 31fa59ea95c8b1cd6ded5cc9a9c2ec1c53fb33b64ec646127da3d0e5c8e82787
test "$(sum "$h")" = c76caae2425b774fa0fe62d35a4942a0e178399cc0c93c006d91be9b0c7f3b15
umask 077
mkdir -- "$2"
cd "$2"
set -C
sed -n '411,418p' "$h" > entries.inc
{
    sed -n '1,1173p;1350,1352p;1417,1438p' "$f"
    echo '}'
} > formats.hpp
sed -n '915,946p' "$h" > grid.inc
awk '
NR<670 || NR>758 {next}
NR==670 {print "template<int Mode>";next}
NR==671 {print "struct Reader {\n    using Iq2Tab = Access<Mode>;";next}
NR==705 || NR==737 {print "      tab.unpack(lo,hi,(aux >> (7*l))&127,";next}
{print}
' "$f" > readers.inc
awk '
NR<1446 || NR>1597 {next}
NR==1446 {sub(/template</,"template<int Mode, ")}
NR==1448 {sub(/expert_group_lane_kernel/,"lane")}
NR==1456 {print "    static_assert(kType==18);"
          print "    using F = Reader<Mode>;"
          print "    using A = Access<Mode>;"
          next}
NR==1459 {print "    __shared__ typename A::Grid iq2_words[256];";next}
NR==1460 {print "    __shared__ typename A::Mask iq2_signs[128];";next}
NR==1491 {print "    if(threadIdx.x<256) iq2_words[threadIdx.x]=A::grid(iq3xxs_grid[threadIdx.x]);"
          print "    if(threadIdx.x<128) iq2_signs[threadIdx.x]=A::signs(ksigns_iq2xs[threadIdx.x]);";next}
NR==1494 {print "    const A tab{iq2_words,iq2_signs};";next}
{print}
' "$f" > lane.inc
test "$(grep -c 'using Iq2Tab = Access' readers.inc)" = 1
test "$(grep -c 'tab.unpack(' readers.inc)" = 2
test "$(grep -c ' lane(' lane.inc)" = 1
test "$(grep -c 'A::grid(' lane.inc)" = 1
test "$(grep -c 'A::signs(' lane.inc)" = 1
