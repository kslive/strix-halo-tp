// SPDX-License-Identifier: MIT
#include "strix_draw.hpp"
#include <cassert>
#include <cstdio>
#include <limits>
#include <array>
namespace sd=strix_draw;
int main() {
    assert(!sd::parse(nullptr)&&!sd::parse("")&&!sd::parse("3")&&!sd::parse("11")&&
           sd::parse("1")==1&&sd::parse("2")==2);
    using F=std::numeric_limits<float>;
    std::array<float,9> v{1.0f,0.625f,1.3f,-1.0f,0.0f,F::infinity(),F::quiet_NaN(),F::denorm_min(),-0.0f};
    unsigned pairs=0,accepted=0;
    for(unsigned a=0;a<4;a++)for(unsigned b=0;b<4;b++)
    for(unsigned i=0;i<v.size();i++)for(unsigned j=0;j<v.size();j++)
    for(unsigned bits=0;bits<256;bits++) {
        const auto x=sd::make(a,0,v[i],721,23,9,!(bits&1),bits&2);
        const auto y=sd::make(b,(bits&4)?0:1,v[j],(bits&8)?32:721,
                              (bits&16)?22:23,(bits&32)?8:9,!(bits&64),bits&128);
        const bool ok=sd::compatible(x,y);
        assert(ok==sd::compatible(y,x));
        assert(ok==(!bits&&a==b&&(a==1||a==2)&&i==j&&i<3));
        ++pairs; accepted+=ok;
    }
    assert(accepted==6 && pairs==331776);
    std::printf("matched draw checks %u accepted %u\n",pairs,accepted);
}
