// SPDX-License-Identifier: MIT
#pragma once
#include "paired_reads.hpp"
#include <algorithm>
#include <array>
#include <cstdint>
#include <limits>
#include <span>
namespace qrows_proof {
using u64=std::uint64_t;
struct Shape {
    enum Direction {down=0,gate,up};
    Direction mode;
    u64 rows,bytes_per_row,quant,copies;
};
struct Counts {
    u64 tensors=0,messages=0,bytes=0,total=0;
    bool operator==(const Counts&)const=default;
};
// Recompute packet sizes using differences of prefix totals. A missed row
// may be invisible in a timer, so validate every boundary as well as the sum.
template<unsigned Part> inline Counts inspect(std::span<const Shape> inventory){
    static_assert(Part==3||Part==5||Part==7);
    constexpr u64 limit=u64{32}<<20;
    static_assert(strix_qrows::kSlotBytes==limit);
    Counts expected;
    unsigned seen=0;
    if(inventory.size()!=3)return {};
    for(const auto a:inventory){
        if(a.mode!=Shape::down && a.mode!=Shape::gate && a.mode!=Shape::up)return {};
        const auto mask=1u<<a.mode;
        if((seen&mask)||a.quant!=42||a.copies!=48)return {};
        seen|=mask;
        const auto n=a.rows,w=a.bytes_per_row;
        if(n!=(a.mode==Shape::down?1310720:512)||w!=(a.mode==Shape::down?90:230400))return {};
        u64 cursor=0;
        const u64 step=limit/w*8/Part;
        if(!strix_qrows::groups<limit,Part>(n,w,[&](size_t start,size_t length,size_t prefix){
            if(start!=cursor||cursor>=n||length!=std::min(n-cursor,step))return false;
            const auto upper=(cursor+length)*Part/8,lower=cursor*Part/8;
            if(prefix!=upper-lower||prefix>length||prefix>limit/w)return false;
            if(prefix){
                expected.messages+=a.copies;
                expected.bytes+=prefix*w*a.copies;
            }
            cursor+=length;
            return true;
        })||cursor!=n)return {};
        expected.tensors+=a.copies;
        expected.total+=a.copies*n*w;
    }
    if(seen!=7||expected.tensors!=144||expected.total!=16986931200ULL||
       expected.bytes*8!=expected.total*Part||expected.messages!=144u*((Part+1)/2))return {};
    return expected;
}
} // namespace qrows_proof
