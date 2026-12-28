// SPDX-License-Identifier: MIT
#include "strix_payload.hpp"
#include <cstdio>

int main() {
    using namespace strix_payload;
    static_assert(profile(nullptr)==0 && profile("")==0 && profile("1")==1 && profile("4")==4);
    static_assert(profile("0")==0 && profile("5")==0 && profile("2x")==0);
    static_assert(limit(0,16384,true,8*MiB)==8*MiB);
    static_assert(limit(1,16384,false,8*MiB)==MiB+96*16384);
    static_assert(limit(2,32768,false,8*MiB)==6*MiB);
    static_assert(limit(3,32768,true,8*MiB)==5*MiB);
    static_assert(limit(4,32768,false,8*MiB)==3*MiB && limit(4,32768,true,8*MiB)==6*MiB);
    static_assert(limit(1,0,false,8*MiB)==8*MiB && limit(2,17,true,8*MiB)==8*MiB);
    static_assert(limit(2,std::size_t(-1),true,8*MiB)==8*MiB);
    unsigned tests=0;
    for (unsigned m=0;m<=4;++m)
        for (unsigned mb=1;mb<=8;++mb)
            for (int phase=0;phase<=1;++phase) {
                std::size_t prev=0;
                for (std::size_t bytes=16;bytes<=131072;bytes+=16) {
                    auto n=limit(m,bytes,phase,mb*MiB);
                    if (n<MiB || n<prev || n>mb*MiB || (n&15u) || (!m && n!=mb*MiB)) return 1;
                    prev=n;
                    ++tests;
                }
            }
    std::printf("payload bounds %u\n",tests);
}
