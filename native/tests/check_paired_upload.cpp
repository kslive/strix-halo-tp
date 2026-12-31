// SPDX-License-Identifier: MIT
#include "../../experiments/paired-upload/paired_upload.hpp"
#ifdef NDEBUG
#undef NDEBUG
#endif
#include <cassert>
#include <cstdio>
#include <cstdint>
#include <stdexcept>
#include <random>
#include <atomic>

using namespace strix_upload;
int main(){
    std::mt19937_64 rnd(122173);
    uint64_t checked=0;
    for(unsigned t=0;t<520;++t){
        const size_t a=1+rnd()%4096,b=1+rnd()%4032,n=1+rnd()%113;
        const size_t total=n*(a+b);
        Split p;
        assert(!p.assign(0,a+b,a,b,n*a,n*b));
        assert(!p.assign(total,0,a,b,n*a,n*b));
        assert(!p.assign(total,a+b,a,b,n*a-1,n*b));
        assert(!p.assign(total,a+b,a,b,n*a,n*b+1));
        assert(!p.assign(total+1,a+b,a,b,n*a,n*b));
        assert(!p.assign(total,a+b,a,b-1,n*a,n*b));
        assert(!p.assign(total,a+b,SIZE_MAX,b,n*a,n*b));
        assert(!p.assign(total,a+b,a,SIZE_MAX,n*a,n*b));
        assert(!p.assign(total,a+b,0,a+b,0,total));
        assert(p.assign(total,a+b,a,b,n*a,n*b));
        std::vector<unsigned char> data(3+total+5);
        for(auto& c:data)c=static_cast<unsigned char>(rnd());
        const auto *v=data.data()+3;
        std::array<std::vector<unsigned char>,2> remote;
        p.run([&](unsigned rank,Span part){
            auto& out=remote.at(rank);
            out.resize(part.bytes());
            for(size_t row=0;row<part.count;++row){
                assert(row*part.stride+part.start+part.width<=total);
                std::memcpy(&out.at(row*part.width),v+row*part.stride+part.start,part.width);
            }
        });
        for(size_t i=0;i<total;++i){
            const auto row=i/(a+b),col=i%(a+b);
            auto actual=col<a?remote[0].at(row*a+col):remote[1].at(row*b+col-a);
            assert(v[i]==actual);
        }
        auto read=[&](unsigned id,void *dst,size_t pos,size_t m){
            assert(pos+m<=remote.at(id).size());
            std::memcpy(dst,&remote.at(id).at(pos),m);
        };
        const size_t limit=t%4==0?1:t%4==1?8192:t%4==2?total+1:rnd()%20000+1;
        assert(p.check(v,read,limit) && !p.check(v,read,0));
        for(auto& buf:remote){
            for(auto pos:{size_t(0),buf.size()/2,buf.size()-1}){
                buf[pos]^=8;
                assert(!p.check(v,read,limit));
                buf[pos]^=8;
            }
        }
        checked+=total;
    }
    Split q;
    assert(q.assign(SIZE_MAX,SIZE_MAX,SIZE_MAX-1,1,SIZE_MAX-1,1));
    for(unsigned mask:{1,2,3}){
        for(int i=0;i<12;++i){
            std::atomic_uint seen{0};
            bool caught=false;
            try {
                q.run([&](unsigned id,Span){
                    seen.fetch_or(1u<<id);
                    if(mask&(1u<<id))throw std::runtime_error(id?"secondary":"primary");
                });
            }catch(std::runtime_error& e){
                assert(!std::strcmp(e.what(),mask==2?"secondary":"primary"));
                caught=true;
            }
            assert(caught && seen==3);
        }
    }
    std::printf("paired upload 520 partitions, %llu bytes, 3120 corruptions, 36 failures\n",
                static_cast<unsigned long long>(checked));
}
