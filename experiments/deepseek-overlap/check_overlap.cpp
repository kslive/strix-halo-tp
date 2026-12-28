// SPDX-License-Identifier: MIT
#include "strix_overlap.hpp"
#include <array>
#include <cassert>
#include <cstdio>
#include <limits>
#include <vector>
namespace s=strix_overlap;
int main() {
    unsigned cases=0,halts=0;
    const unsigned masks[]{0,15,5,4,1,5,13,10,5,5};
    for (unsigned option=0;option<10;option++) {
        char str[]{static_cast<char>('0'+option),0};
        auto p=s::decode(str);
        assert(p.mask==masks[option]);
        for(unsigned site=1;site<=8;site*=2)for(unsigned rows=0;rows<=18;rows++)
        for(unsigned ok=0;ok<4;ok++) {
            const auto v=s::budget(p,static_cast<s::Site>(site),rows,ok&1,ok&2);
            assert(bool(v)==(bool(p.mask&site)&&ok==3&&rows>=1&&rows<=6));
            assert(v<=10*1024*1024 && !(v%128));
            ++cases;
        }
    }
    assert(!s::decode(nullptr).mask);
    for(const char* x:{"","-1","12","1 "," 2","x"})assert(!s::decode(x).mask);
    assert(!s::bound(48,64,UINTPTR_MAX-15));
    assert(!s::bound(SIZE_MAX,1024,64));
    assert(!s::bound(256,256,7));

    // Model tiny expert tables and all legal top-6 widths. Ignore missing
    // routes and reject misaligned, oversized or nonintegral tables.
    constexpr unsigned pitch=384,count=12;
    alignas(128) std::uint8_t a[768]{},b[512]{},experts[pitch*count]{};
    alignas(128) std::int32_t ids[36]{};
    for(unsigned i=0;i<36;i++) {
        constexpr std::int32_t map[]{0,11,-1,12,INT32_MIN,1,1,7,INT32_MAX};
        ids[i]=map[i%9];
    }
    for(unsigned n=1;n<=6;n++)for(unsigned limit=0;limit<18000;limit+=89)
    for(unsigned mode=0;mode<3;++mode) {
        s::Read r{};
        r.a=s::prefix(a,sizeof(a),limit);
        if(mode)r.b=s::prefix(b,sizeof(b),limit-r.a.bytes);
        if(mode!=1)s::extend(r,experts,sizeof(experts),ids,count,n*6,limit);
        assert(r.total()<=limit && r.total()<=sizeof(a)+sizeof(b)+pitch*n*6);
        for(unsigned i=0;i<r.total()+256;i+=4) {
            const auto* p=s::lookup(r,i);
            const auto offset=i-r.a.bytes-r.b.bytes;
            if (i<r.a.bytes) assert(p==a+i);
            else if (i<r.a.bytes+r.b.bytes) assert(p==b+(i-r.a.bytes));
            else if (offset<r.tail) {
                assert(offset/pitch<n*6);
                auto id=std::uint32_t(ids[offset/pitch]);
                if (id<count) assert(p==experts+pitch*id+offset%pitch);
                else {assert(!p);++halts;}
            } else assert(!p);
            if(p)assert(p[0]==0&&p[3]==0);
            assert(!s::lookup(r,i+1));
            cases+=2;
        }
        assert(!s::lookup(r,UINT32_MAX-3));
    }
    for(unsigned slots:{0,1,2,7,35,37,42}) {
        s::Read r{};
        s::extend(r,experts,sizeof(experts),ids,count,slots,4096);
        assert(!r.total());
    }
    s::Read r{};
    s::extend(r,experts,sizeof(experts)-1,ids,count,6,4096);
    s::extend(r,experts,sizeof(experts),nullptr,count,6,4096);
    s::extend(r,experts,sizeof(experts),ids,0,6,4096);
    s::extend(r,nullptr,sizeof(experts),ids,count,6,4096);
    s::extend(r,experts,sizeof(experts),ids,1025,6,4096);
    s::extend(r,experts,sizeof(experts),ids,count,6,UINT32_MAX);
    assert(!r.total()&&halts);
    std::printf("overlap checks=%u skipped=%u\n",cases,halts);
}
