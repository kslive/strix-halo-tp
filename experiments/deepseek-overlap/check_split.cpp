// SPDX-License-Identifier: MIT
#include "strix_split.hpp"
#include <cassert>
#include <cstdio>
#include <cstring>
#include <thread>
struct Block {
    std::int32_t tail=0;
    std::int32_t drafts[5]={};
    std::uint64_t rng=0;
};
static_assert(sizeof(Block)==32);
namespace sp=strix_split;
int main() {
    assert(!sp::parse(nullptr)&&!sp::parse("")&&!sp::parse("11")&&!sp::parse("-1"));
    unsigned checks=0,enabled=0;
    for(int a=-1;a<=6;++a)for(int b=-1;b<=6;++b)
    for(unsigned u=0;u<=5;++u)for(unsigned v=0;v<=5;++v)
    for(unsigned bits=0;bits<64;++bits) {
        Block x{},y{};
        x.tail=a; y.tail=b;
        x.rng=0x456789; y.rng=0x99887;
        for(int i=0;i<5;++i){
            if(i<a)x.drafts[i]=13000+i;
            if(i<b)y.drafts[i]=14000+i;
        }
        if((bits&16)&&a<5)x.drafts[4]=7;
        if((bits&32)&&b<5)y.drafts[4]=7;
        auto left=x,right=y;
        bool l=sp::offer(x,u,!(bits&1),bits&2),r=sp::offer(y,v,!(bits&4),bits&8);
        const auto p=sp::agree(x,y,u,l),q=sp::agree(y,x,v,r);
        assert(p==q);
        unsigned want=0;
        if(!bits&&u==v&&u&&u<=4&&a>=0&&b>=0&&a<5&&b<5&&((a>0)!=(b>0))){
            if(u==1||u==2||(u==3&&a+b<=2)||(u==4&&a+b>=3))want=u==2?2:1;
        }
        assert(p==want);
        if(l){assert(a>=0&&a<5);x.drafts[4]=0;}
        if(r){assert(b>=0&&b<5);y.drafts[4]=0;}
        assert(!std::memcmp(&x,&left,sizeof x)&&!std::memcmp(&y,&right,sizeof y));
        enabled+=p!=0; ++checks;
    }
    for(unsigned n=0;n<8;++n)for(unsigned p=0;p<4;++p) {
        sp::Scope s(p,n);
        for(unsigned j=0;j<9;++j)assert(sp::active.applies(j)==(p&&p<=2&&n>=2&&n<=5&&j==n));
        {sp::Scope inner(0,0); assert(!sp::active.applies(3));}
        assert(sp::active.order==p&&sp::active.rows==n);
    }
    { sp::Scope s(1,3);
      std::thread a([](){assert(!sp::active.applies(3));});
      a.join();assert(sp::active.applies(3)); }
    assert(sp::active.order==0&&checks==147456&&enabled==24);
    std::printf("split decisions %u enabled %u\n",checks,enabled);
}
