// SPDX-License-Identifier: MIT
#include "strix_mid.hpp"
#include <algorithm>
#include <array>
#include <cstdio>
#include <cstdlib>
#include <limits>

static std::size_t count{};
static void require(bool x) { if (!x) std::abort(); ++count; }
int main() {
    namespace m=strix_mid;
    constexpr std::size_t max=std::numeric_limits<std::size_t>::max();
    constexpr std::size_t mb=1048576;
    constexpr unsigned budgets[]{0,2,4,8,8,8,0,0,0,0};
    constexpr unsigned groups[]{0,80,80,80,40,160,0,0,0,0};
    require(!m::decode(nullptr).mib);
    for (auto x:{""," 1","1 ","+1","-1","10","03","a","A","9","05"})
        require(!m::decode(x).blocks);
    for (unsigned i=0;i<10;++i) {
        char label[]{char('0'+i),0};
        auto p=m::decode(label);
        require(p.mib==budgets[i] && p.blocks==groups[i]);
        for (auto size:std::array<std::size_t,12>{0,1,15,16,17,mb,4*mb-1,6266880,
                                                 8*mb-1,8*mb+1,9*mb,max})
            for (std::size_t a=0;a<80;++a)
                for (std::size_t n=0;n<10;++n)
                    for (int mask=0;mask<4;++mask) {
                        auto got=m::prefix(p,n,(mask&1)!=0,(mask&2)!=0,size,a);
                        std::size_t want=0;
                        if (n>=1 && n<=6 && mask==3 && a && a%16==0 && size<=max-a)
                            want=std::min(size,mb*budgets[i])/16*16;
                        require(got==want);
                    }
    }
    for (unsigned i=0;i<=12;++i)
        for (unsigned b=0;b<=192;++b) {
            const bool ok=((i==2 || i==4) && b==80) ||
                          (i==8 && (b==40 || b==80 || b==160));
            require(m::prefix({i,b},2,true,true,mb,16)==(ok?mb:0));
        }

    for (std::size_t rows=1;rows<=36;++rows) {
        for (std::size_t cols=1;cols<=4096;++cols) {
            auto bytes=(rows*cols*4+15)/16*16;
            auto lim=bytes+64;
            require(m::end(64,lim,64,rows,cols,cols,4)==lim);
            require(!m::end(64,lim-1,64,rows,cols,cols,4));
            require(!m::end(64,lim,48,rows,cols,cols,4));
            require(!m::end(63,lim,63,rows,cols,cols,4));
            require(!m::end(64,lim,64,rows,cols,cols-1,4));
            require(!m::end(64,lim,64,rows,cols,cols,2));
            require(!m::end(0,max,max-15,rows,cols,cols,4));
        }
    }
    for (std::size_t n=1;n<=6;++n) {
        const auto cap=n*7*1024*4;
        const auto shared=m::end(0,cap,0,n,1024,1024,4);
        require(shared==4*1024*n);
        require(m::end(shared,cap,shared,6*n,1024,1024,4)==cap);
    }
    for (auto bad:std::array<std::size_t,4>{0,4097,65536,max}) {
        require(!m::end(0,max,0,1,bad,bad,4));
        require(!m::end(0,max,0,bad,1,1,4));
    }
    require(!m::end(0,max,0,37,1,1,4));
    require(!m::end(0,1,16,1,1,1,4));
    std::printf("mid checks=%zu\n",count);
}
