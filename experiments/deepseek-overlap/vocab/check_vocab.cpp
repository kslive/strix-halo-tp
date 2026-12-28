// SPDX-License-Identifier: MIT
#include "strix_vocab.hpp"
#include <cassert>
#include <cstdio>
#include <cstring>
#include <thread>
#include <vector>
#include <algorithm>
#include <numeric>
struct Block {
    std::int32_t tail=0;
    std::int32_t drafts[5]={};
    std::uint64_t rng=0;
};
static_assert(sizeof(Block)==32);
namespace sp=strix_vocab;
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
        if((bits==0||bits==10)&&u==v&&u&&u<=4&&a>=0&&b>=0&&a<5&&b<5&&((a>0)!=(b>0))){
            want=u;
        }
        assert(p==want);
        if(l){assert(a>=0&&a<5);x.drafts[4]=0;}
        if(r){assert(b>=0&&b<5);y.drafts[4]=0;}
        assert(!std::memcmp(&x,&left,sizeof x)&&!std::memcmp(&y,&right,sizeof y));
        enabled+=p!=0; ++checks;
    }
    for(unsigned n=0;n<8;++n)for(unsigned p=0;p<6;++p) {
        sp::Scope s(p,n);
        for(unsigned j=0;j<9;++j)assert(sp::active.applies(j)==(p&&p<=4&&n>=2&&n<=5&&j==n));
        {sp::Scope inner(0,0); assert(!sp::active.applies(3));}
        assert(sp::active.order==p&&sp::active.rows==n);
    }
    { sp::Scope s(1,3);
      std::thread a([](){assert(!sp::active.applies(3));});
      a.join();assert(sp::active.applies(3)); }
    assert(sp::active.order==0&&checks==147456&&enabled==64);
    std::printf("vocabulary decisions %u enabled %u\n",checks,enabled);
    unsigned long long compared=0,transfers=0;
    for(unsigned rank=0;rank<2;++rank){
        const unsigned width=rank?sp::second:sp::first;
        const unsigned total=width*sp::row_bytes;
        for(unsigned x=0;x<16;++x){
            const auto need=16+sp::max_rows*sp::first*4;
            assert(sp::fits(rank,sp::dim-(x&1),width-(x&2),total-(x&4),need-(x&8))==(x==0));
        }
    }
    assert(!sp::fits(2,sp::dim,sp::second,sp::second*sp::row_bytes,1u<<24));
    for(unsigned n=2;n<=sp::max_rows;++n)for(unsigned p=1;p<=4;++p){
        std::vector<unsigned> original(n*sp::vocabulary);
        std::iota(original.begin(),original.end(),1u);
        std::vector<unsigned> scratch(original.size(),0),out(original.size(),0);
        unsigned complete[2]={},end=0;
        for(unsigned index=0;index<sp::parts(p);++index){
            const auto part=sp::piece(p,index);
            assert(part.start==complete[0]&&part.start==complete[1]);
            assert(n*part.start*2==end);
            for(unsigned r=0;r<2;++r){
                assert(part.cols(r)>0&&part.cols(r)%256==0);
                assert(part.start+part.cols(r)<=(r?sp::second:sp::first));
                assert(std::uint64_t(part.start+part.cols(r))*sp::row_bytes<=
                       std::uint64_t(r?sp::second:sp::first)*sp::row_bytes);
                complete[r]+=part.cols(r);
            }
            // Simulate each rank's contiguous result, row-major gather,
            // then execute the independent copy schedule.
            for(unsigned row=0;row<n;++row){
                for(unsigned r=0;r<2;++r){
                    auto start=row*sp::vocabulary+(r?sp::first:0)+part.start;
                    std::copy_n(original.begin()+start,part.cols(r),scratch.begin()+end);
                    end+=part.cols(r);
                }
            }
            for(unsigned r=0;r<2;++r)for(unsigned row=0;row<n;++row){
                auto src=part.source(n,row,r),dst=part.dest(row,r),len=part.cols(r);
                assert(src+len<=end&&dst+len<=out.size());
                assert(!out[dst]&&!out[dst+len-1]);
                std::copy_n(scratch.begin()+src,len,out.begin()+dst);
                ++transfers;
            }
        }
        assert(complete[0]==sp::first&&complete[1]==sp::second&&end==out.size());
        assert(out==original);
        compared+=out.size();
    }
    assert(compared==7239680&&transfers==252);
    std::printf("words %llu copies %llu\n",compared,transfers);
}
