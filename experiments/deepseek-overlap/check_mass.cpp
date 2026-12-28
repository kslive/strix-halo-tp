// SPDX-License-Identifier: MIT
#include "strix_mass.hpp"
#include <array>
#include <cassert>
#include <cmath>
#include <cstdio>
#include <limits>
#include <string>

int main() {
    using strix_mass::prefix;
    constexpr float stock=0.6F;
    static_assert(strix_mass::parse(nullptr)==0);
    for(const char* bad:{"","-1","8","3  ","01","7!","100"})assert(strix_mass::parse(bad)==0);
    for(unsigned m=0;m<8;++m)assert(strix_mass::parse(std::to_string(m).c_str())==m);
    constexpr float a[]{0.F,0.15F,0.20F,0.30F,0.45F,0.59F,0.60F,0.75F,0.85F,1.F};
    constexpr float thresholds[]{stock,0.15F,0.30F,0.45F,0.75F,0.85F,0.F,stock};
    constexpr float rise[]{0.2F,0.3F,0.45F,0.6F,0.75F};
    std::array<float,5> top{};
    unsigned cases=0;
    for(unsigned state=0;state<100000;++state) {
        unsigned digits=state;
        for(auto& x:top) { x=a[digits%10]; digits/=10; }
        for(unsigned n=0;n<=5;++n) {
            unsigned prev=5;
            for(unsigned m:{6,1,2,3,0,4,5,7,9}) {
                unsigned expected=n;
                for(unsigned j=n;j>0;--j) {
                    const auto threshold=m==7?rise[j-1]:thresholds[m>7?0:m];
                    if(top[j-1]<threshold)expected=j-1;
                }
                const auto actual=prefix(m,top.data(),n,stock);
                assert(actual==expected && actual<=n);
                if(m<7)assert(actual<=prev);
                prev=actual;
                ++cases;
            }
        }
    }
    assert(!prefix(4,nullptr,1,stock));
    assert(!prefix(2,top.data(),6,stock));
    for(unsigned m=0;m<8;++m)for(unsigned j=0;j<5;++j) {
        for(float invalid:{-0.1F,1.1F,std::numeric_limits<float>::quiet_NaN(),std::numeric_limits<float>::infinity()}) {
            top.fill(1.F);top[j]=invalid;
            assert(prefix(m,top.data(),5,stock)==j);
        }
    }
    std::printf("sampled draft prefix cases=%u invalid=160\n",cases);
}
