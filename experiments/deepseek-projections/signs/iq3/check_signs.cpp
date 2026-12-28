// SPDX-License-Identifier: MIT
#include "strix_iq3.hpp"
#include <bit>
#include <cstdio>
#include <cstdlib>
#include <iterator>
constexpr uint32_t table[]={
#include "grid.inc"
};
constexpr uint8_t codes[]={
#include "entries.inc"
};
static_assert(std::size(table)==256 && std::size(codes)==128);
template<int Mode> void check() {
    using A=strix_iq3::Access<Mode>;
    typename A::Grid words[256];
    typename A::Mask masks[128];
    for(unsigned i=0;i<256;++i) words[i]=A::grid(table[i]);
    for(unsigned i=0;i<128;++i) masks[i]=A::signs(codes[i]);
    const A a{words,masks};
    for(unsigned i=0;i<256;++i) for(unsigned j=0;j<256;++j)
        for(unsigned s=0;s<128;++s) {
            float w[8];
            a.unpack(i,j,s,w);
            for(unsigned k=0;k<8;++k) {
                unsigned v=((k<4?table[i]:table[j])>>(8*(k&3)))&255u;
                if(!v || v>127) std::abort();
                float expected=(codes[s]>>k)&1u?-float(v):float(v);
                if(std::bit_cast<uint32_t>(w[k])!=std::bit_cast<uint32_t>(expected))
                    std::abort();
            }
        }
    std::printf("mode %d groups 8388608 words 67108864 bytes %zu\n",Mode,sizeof(words)+sizeof(masks));
}
int main() {
    check<0>();check<1>();check<2>();check<3>();check<4>();
}
