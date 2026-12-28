// SPDX-License-Identifier: MIT
#include "strix_ahead.hpp"
#include <cassert>
#include <initializer_list>
#include <cstdio>
namespace s=strix_ahead;
int main() {
    unsigned cases=0,active=0;
    for (unsigned option=0;option<10;option++) {
        char str[]{static_cast<char>('0'+option),0};
        const auto p=s::decode(str);
        unsigned want=option?7:0;
        assert(p.mask==want);
        for(unsigned site=1;site<=4;site*=2)for(unsigned rows=0;rows<=10;rows++)
        for(unsigned ok=0;ok<8;ok++) {
            const auto v=s::budget(p,static_cast<s::Site>(site),rows,ok&1,ok&2,ok&4);
            ++cases;
            assert(bool(v)==(bool(want&site)&&ok==7&&rows&&rows<=6));
            assert(v<=20971520);
            constexpr unsigned mb[]={0,8,10,12,16,20,8,8,12,12};
            constexpr unsigned blocks[]={0,80,80,80,80,80,40,160,40,160};
            assert(!v || (v==mb[option]*1048576u && p.blocks==blocks[option]));
            active+=(v!=0);
            for(unsigned a=0;a<64;a++)for(auto size:{std::size_t(0),std::size_t(1),std::size_t(15),
                     std::size_t(16),std::size_t(23),std::size_t(129),std::size_t(24000000)}) {
                const auto n=s::bound(size,v,a);
                assert(n<=size && n<=v && !(n%16));
                if (!a || a%16)assert(!n);
                else assert(n==((v<size?v:size)/16)*16);
                ++cases;
            }
        }
    }
    assert(!s::decode(nullptr).mask);
    for(const char* x:{"","-1","12","1 "," 2","x"})assert(!s::decode(x).mask);
    assert(!s::bound(48,64,UINTPTR_MAX-15));
    assert(!s::bound(SIZE_MAX,1024,64));
    assert(!s::budget({7,20481,80},s::next,2,true,true,true));
    assert(!s::budget({7,16384,161},s::output,2,true,true,true));
    assert(active==162);
    std::printf("policy cases=%u enabled=%u\n",cases,active);
}
