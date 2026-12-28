// SPDX-License-Identifier: MIT
#include "strix_books.hpp"
#include <cstdio>
#include <cstdlib>
#include <algorithm>
namespace {
using namespace strix_books;
unsigned checks{},taken{};
void require(bool ok) {
    ++checks;
    if(!ok)std::abort();
}
alignas(16) float x[32],y[32];
alignas(16) int32_t w[32],up[32],p[32];
void trials() {
    require(!parse(nullptr));
    for(auto s:{"","0","4","5","-1","1 ","01","1a","a","123"})require(!parse(s));
    require(parse("1")==1 && parse("2")==2 && parse("3")==3);
    for(unsigned policy=0;policy<=4;++policy) for(int type:{16,17,18,19,21,22,39})
    for(unsigned n=0;n<10;++n) for(bool g:{false,true}) {
        unsigned m=g?1152:2560,k=g?5120:2304;
        const auto pitch=uint64_t(m)*k/256*(type==16?66:98);
        const View orig{w,g?up:nullptr,g?x:nullptr,p,x,y,pitch,m,k,n,n*6,k,g?6u:1u,type,1,0,false};
        unsigned expected=0;
        if(n>=2 && n<=6 && policy>=1 && policy<=3) {
            if(type==16 && !g && (policy==1||policy==3))expected=1;
            if(type==18 && (policy==2||policy==3))expected=(g?gate_mode:down_mode)[n-2];
        }
        require(unsigned(select(orig,policy))==expected);
        taken+=expected!=0;
        for(int i=0;i<19;++i) {
            auto a=orig;
            switch(i){
                case 0:a.w=nullptr;break;
                case 1:a.plan=nullptr;break;
                case 2:a.x=nullptr;break;
                case 3:a.y=nullptr;break;
                case 4:a.indirect=true;break;
                case 5:a.zero_dropped=0;break;
                case 6:a.unordered=1;break;
                case 7:a.slots++;break;
                case 8:a.step--;break;
                case 9:a.x=x+1;break;
                case 10:a.m++;break;
                case 11:a.k--;break;
                case 12:a.per++;break;
                case 13:a.pitch+=1;break;
                case 14:a.scale=g?nullptr:x;break;
                case 15:a.up=g?nullptr:up;break;
                case 16:a.type=39;break;
                case 17:a.n=0xffffffffu;break;
                case 18:a.pitch=0;break;
            }
            require(select(a,policy)==Path::stock);
        }
    }
    require(taken>=10);
}
}
int main() {
    trials();
    std::printf("checks %u selected %u\n",checks,taken);
}
