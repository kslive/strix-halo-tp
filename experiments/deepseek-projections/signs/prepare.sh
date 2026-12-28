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
awk '
NR==392 || NR==479 || NR==670 { print "template<int Mode>"; next }
NR==393 || NR==480 || NR==671 {
    t=NR==393 ? 16 : NR==480 ? 17 : 18
    print "struct Reader<" t ",Mode> {"
    print "    using Iq2Tab = Access<" t ",Mode>;"
    next
}
NR>=394 && NR<=475 || NR>=481 && NR<=568 || NR>=672 && NR<=758 {print}
NR==1154 || (NR>=1156 && NR<=1169) {print}
NR==1155 {print "__device__ __forceinline__ void StageGrid(uint32_t* words) {"}
NR==1172 {print "}"}
' "$f" > readers.inc
awk '
NR<1446 || NR>1597 {next}
NR==1446 {sub(/template</,"template<int Mode, ")}
NR==1448 {sub(/expert_group_lane_kernel/,"lane")}
NR==1456 {print "    using F = Reader<kType,Mode>;"
          print "    using A = Access<kType,Mode>;"
          next}
NR==1459 {sub(/F::kIq2Words \?/,"A::local_grid ?")}
NR==1460 {sub(/F::kIq2Words \?/,"A::local_signs ?")}
NR==1491 {sub(/StageIq2<kType>/,"stage<kType,Mode>")}
NR==1494 {print "    const A tab{{iq2_words},{iq2_signs}};";next}
{print}
' "$f" > lane.inc
test "$(grep -c 'using Iq2Tab = Access' readers.inc)" = 3
test "$(grep -c 'tab.signs\[' readers.inc)" = 6
test "$(grep -c ' lane(' lane.inc)" = 1
test "$(grep -c 'stage<kType,Mode>' lane.inc)" = 1
test "$(grep -c 'A::local_' lane.inc)" = 2
