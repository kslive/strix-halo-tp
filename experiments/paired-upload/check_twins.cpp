// SPDX-License-Identifier: MIT
#include <random>
#include <array>
#include <cstdint>
#include <algorithm>
#include <cassert>
#include <limits>
#include <vector>
#include <cstdio>

int main(){
    std::mt19937 rng(47012);
    unsigned long long pairs=0,solo=0,batches=0;
    for(unsigned n=2;n<=4;n++)for(unsigned repeat=0;repeat<24000;repeat++) {
        unsigned stride=(repeat%3==0)?256:(repeat%3==1)?8:rng()%249+8;
        unsigned offset=rng()%16;
        std::vector<int> view(offset+stride*(n-1)+8,-783);
        std::array<int,256> flag{};
        int ceiling=repeat%4==0?8:repeat%4==1?16:repeat%4==2?32:256;
        for(unsigned t=0;t<n;++t) {
            flag.fill(0);
            for(unsigned k=0;k<8;++k){
                int v;
                do { v=int(rng()%ceiling); } while(flag[v]);
                flag[v]=1;
                if((repeat%13)==0 && k>0)v=view[offset+t*stride];
                if((repeat%7)==0 && k%2==0)v=-1;
                view[offset+t*stride+k]=v;
            }
        }
        auto id=[&](unsigned q){return view.at(offset+(q/8)*stride+q%8);};
        auto route=[&](unsigned key,unsigned wave){
            int expert=id(key);
            if(expert<0)return int(key);
            uint32_t hit=0;
            for(unsigned lane=0;lane<wave;++lane){
                if(lane<8*n && id(lane)==expert)hit+=uint32_t(1)<<(lane&31);
            }
            for(unsigned t=0;t<n;++t){
                uint32_t bits=(hit>>(t*8))&255u;
                if(bits&(bits-1u))return int(key);
            }
            uint32_t me=1u<<key;
            assert(hit&me);
            uint32_t left=hit&(me-1),later=hit&~(me|(me-1u));
            if(__builtin_popcount(left)&1)return -1;
            return !later?int(key):__builtin_ctz(later);
        };
        std::array<unsigned,32> writes{};
        for(unsigned q=0;q<8*n;++q) {
            int v=route(q,32);
            assert(v==route(q,64));
            std::vector<unsigned> jobs;
            bool dupe=false;
            for(unsigned p=0;p<8*n;++p)if(id(q)==id(p)) {
                if(!jobs.empty() && jobs.back()/8==p/8)dupe=true;
                jobs.push_back(p);
            }
            const auto idx=std::find(jobs.begin(),jobs.end(),q)-jobs.begin();
            int check=(id(q)<0||dupe)?int(q):idx%2?-1:(size_t(idx+1)<jobs.size()?int(jobs[idx+1]):int(q));
            assert(check==v);
            if(v<0)continue;
            ++writes[q];
            if(v==int(q)){++solo;continue;}
            assert(int(q)<v && v<int(8*n) && id(q)>=0 && id(q)==id(unsigned(v)));
            ++writes[v];++pairs;
            for(unsigned g:{8u,1u}){
                uint32_t k=g==1?6144:1024,m=g==1?1024:6144;
                assert((unsigned(v)%8%g)*k+(unsigned(v)>>3)*k*g==k*(g==1?unsigned(v)/8:unsigned(v)));
                assert((unsigned(v)%8)*m+(unsigned(v)>>3)*m*8==m*unsigned(v));
            }
        }
        for(unsigned q=0;q<32;++q)assert(writes[q]==unsigned(q<8*n));
        ++batches;
    }
    assert(solo+2*pairs==1728000 && pairs>110000);
    std::printf("%llu batches, %llu pairs, %llu singles, every slot written once\n",batches,pairs,solo);
}
