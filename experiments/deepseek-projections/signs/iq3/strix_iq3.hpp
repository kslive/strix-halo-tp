// SPDX-License-Identifier: MIT
// Staging alternatives for the 256 IQ3_XXS codewords. All magnitudes in
// this codebook are positive integers representable in a signed byte.
#pragma once
#include <cstdint>
#include <type_traits>
#if defined(__HIPCC__)
#define STRIX_Q3 __host__ __device__ __forceinline__
#define STRIX_Q3_UNROLL _Pragma("unroll")
#else
#define STRIX_Q3 inline
#define STRIX_Q3_UNROLL
#endif
namespace strix_iq3 {
struct alignas(8) Pair { uint32_t v[2]; };
struct alignas(16) Quad { uint32_t v[4]; };
struct alignas(16) Oct { uint32_t v[8]; };
struct Half2 { _Float16 x,y; };
static_assert(sizeof(Half2)==4 && sizeof(float)==4);
STRIX_Q3 uint32_t bytes_mask(uint32_t s) {
    // Spread four bits to bit zero of each byte and replicate inside it.
    return (((s & 15u)*0x00204081u)&0x01010101u)*255u;
}
STRIX_Q3 uint32_t short_mask(uint32_t s) {
    return ((s&1u)<<15)|((s&2u)<<30);
}
STRIX_Q3 uint32_t half_pair(uint32_t g) {
    const Half2 p{static_cast<_Float16>(g&255u),static_cast<_Float16>((g>>8)&255u)};
    return __builtin_bit_cast(uint32_t,p);
}
// 0   signed bytes with packed byte arithmetic
// 1   two pairs of half values and one bit per sign in each half
// 2   as 1, but a single 32-bit mask shared by the four pairs
// 3   unsigned float magnitudes and full size sign masks
// 4   as 1 with the original kernel's column reuse path enabled
template<int Mode> struct Access {
    static_assert(0<=Mode && Mode<=4);
    using Grid=std::conditional_t<Mode==0,uint32_t,std::conditional_t<Mode==3,Quad,Pair>>;
    using Mask=std::conditional_t<Mode==0,Pair,std::conditional_t<Mode==2,uint32_t,
               std::conditional_t<Mode==3,Oct,Quad>>>;
    const Grid* words;
    const Mask* masks;
    STRIX_Q3 static Grid grid(uint32_t g) {
        if constexpr(Mode==0) return g;
        else if constexpr(Mode==3) {
            Quad q{};
            STRIX_Q3_UNROLL
            for(int i=0;i<4;++i) {
                const float f=static_cast<float>((g>>(8*i))&255u);
                q.v[i]=__builtin_bit_cast(uint32_t,f);
            }
            return q;
        } else return Pair{{half_pair(g),half_pair(g>>16)}};
    }
    STRIX_Q3 static Mask signs(uint32_t s) {
        if constexpr(Mode==0) return Pair{{bytes_mask(s),bytes_mask(s>>4)}};
        else if constexpr(Mode==2) return ((s&0x55u)<<9)|((s&0xaau)<<24);
        else if constexpr(Mode==3) {
            Oct q{};
            STRIX_Q3_UNROLL
            for(int i=0;i<8;++i) q.v[i]=((s>>i)&1u)<<31;
            return q;
        } else return Quad{{short_mask(s),short_mask(s>>2),short_mask(s>>4),short_mask(s>>6)}};
    }
    STRIX_Q3 void unpack(uint32_t lo,uint32_t hi,uint32_t code,float* w) const {
        const Grid g[2]{words[lo],words[hi]};
        const auto m=masks[code];
        if constexpr(Mode==0) {
            STRIX_Q3_UNROLL
            for(int j=0;j<2;++j) {
                // For negative lanes, complement and add one. The smallest
                // magnitude is positive, so no carry can cross a byte.
                const uint32_t v=(g[j]^m.v[j])+(m.v[j]&0x01010101u);
                STRIX_Q3_UNROLL
                for(int i=0;i<4;++i) {
                    const auto b=static_cast<uint8_t>(v>>(8*i));
                    w[4*j+i]=static_cast<float>(__builtin_bit_cast(int8_t,b));
                }
            }
        } else if constexpr(Mode==3) {
            STRIX_Q3_UNROLL
            for(int j=0;j<8;++j)
                w[j]=__builtin_bit_cast(float,g[j/4].v[j%4]^m.v[j]);
        } else {
            STRIX_Q3_UNROLL
            for(int j=0;j<4;++j) {
                uint32_t mask;
                if constexpr(Mode==2) mask=(m<<(6-2*j))&0x80008000u;
                else mask=m.v[j];
                const auto p=__builtin_bit_cast(Half2,g[j/2].v[j%2]^mask);
                w[2*j]=static_cast<float>(p.x);
                w[2*j+1]=static_cast<float>(p.y);
            }
        }
    }
};
} // namespace strix_iq3
#undef STRIX_Q3
#undef STRIX_Q3_UNROLL
