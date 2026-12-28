// SPDX-License-Identifier: MIT
// Included after the pinned Gufo definitions. The generated kernel retains
// the original workgroup geometry, activation path, accumulation and stores.
#pragma once
#include "strix_signs.hpp"
namespace strix_signs {
// 0   original grid and sign table in LDS
// 1   original grid in LDS, signs expanded in registers
// 2   both tables read in place
// 3   grid read in place, signs expanded in registers
// 4   grid in LDS, sign table read in place
template<int T, int Mode> struct Access {
    static_assert(T==16 || T==17 || T==18);
    static_assert(0<=Mode && Mode<=4);
    static constexpr bool local_grid = (Mode&2)==0;
    static constexpr bool local_signs = Mode==0;
    struct Words {
        const uint32_t* p;
        __device__ __forceinline__ uint32_t operator[](uint32_t i) const {
            if constexpr (local_grid) return p[i];
            else if constexpr (T==18) return iq3xxs_grid[i];
            else {
                const uint64_t pair=Iq2GridTable<T>()[i>>1];
                return static_cast<uint32_t>(pair >> (32u * (i&1u)));
            }
        }
    } words;
    struct Signs {
        const uint8_t* p;
        __device__ __forceinline__ uint8_t operator[](uint32_t i) const {
            if constexpr (local_signs) return p[i];
            else if constexpr (Mode&1) return expand(i);
            else return ksigns_iq2xs[i];
        }
    } signs;
};
// Only the table accessors change. No conversion via aliased u32 pointers.
template<int T,int Mode> struct Reader;
#include "readers.inc"
template<int T,int Mode>
__device__ __forceinline__ void stage(uint32_t* words,uint8_t* signs) {
    if constexpr (Mode==0) StageIq2<T>(words,signs);
    else if constexpr (Access<T,Mode>::local_grid) StageGrid<T>(words);
}
#include "lane.inc"
} // namespace strix_signs
