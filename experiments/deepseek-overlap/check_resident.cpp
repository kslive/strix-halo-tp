// SPDX-License-Identifier: MIT
#include "strix_resident.hpp"
#include <cassert>
#include <cstdio>

int main() {
    using namespace strix_batch;
    static_assert(max_rows==6);
    Prepared p{};
    p.temperature=1.F;
    unsigned cases=0;
    for(unsigned mode=0;mode<7;++mode)for(unsigned m=0;m<9;++m){
        p.size=length(mode,m);
        const unsigned expected=m<2||m>6||mode==0||mode>=5||
            (mode==3&&m<3)||(mode==4&&m<4)?0:(mode==2&&m>3?3:m);
        assert(expected==p.size);
        for(unsigned base=0;base<128;++base) {
            for(unsigned k=0;k<=max_rows;++k)p.draws.values[k]=(base+k)/256.;
            for(unsigned row=0;row<8;++row)for(unsigned start=0;start<7;++start) {
                for(unsigned flag=0;flag<4;++flag) {
                    const double u=(base+start)/256.;
                    const double v=(base+start+1+(flag&1))/256.;
                    const bool possible=row<p.size && start==row && flag==0;
                    assert(p.hit(row,(flag&2)?0.5F:1.F,u,v)==possible);
                    ++cases;
                }
            }
        }
    }
    std::printf("uniform alignment cases=%u\n",cases);
}
