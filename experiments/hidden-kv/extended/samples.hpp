// SPDX-License-Identifier: MIT
// Standalone attention experiment with synthetic, shared Q8_0 K and V.
#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <vector>
#define VALID(c) do { if (!(c)) {std::fprintf(stderr,"bad check at %d\n",__LINE__);std::exit(2);} } while(0)
namespace sample {
using std::size_t;
constexpr size_t hk=576,hv=512,heads=32,block=34,step=hk/32*block;
constexpr uint16_t masked=0xfc00;
struct form { size_t n,active; };
constexpr std::array<form,32> shapes{{
    {1,1},{1,257},{2,31},{2,514},{3,15},{3,1008},{4,175},{4,497},{5,61},{6,33},{7,111},{8,68},{9,73},{12,121},{15,39},{16,47},{17,79},{20,103},{24,56},{28,321},{31,57},{32,67},{33,157},{45,501},{47,73},{48,75},{49,345},{58,266},{63,301},{64,773},{65,459},{83,1013}
}};
struct random {
    uint64_t state;
    uint32_t next() {
        state ^= state << 13;
        state ^= state >> 7;
        state ^= state << 17;
        return uint32_t(state >> 11);
    }
};
using bits=std::vector<uint8_t>;
inline void row(uint8_t *p,random& gen){
    for(size_t col=0;col<hk/32;++col){
        const unsigned r=gen.next();
        // Always finite scales in [1/128,1/32), a mix of signs.
        const uint16_t val=uint16_t(0x2000u+(r&2047u)+(r&0x8000u));
        std::memcpy(p,&val,2);
        for(size_t k=0;k<32;++k) p[k+2]=uint8_t(1+(gen.next()%255u));
        p+=block;
    }
}
struct fixture {
    const size_t n,active,capacity;
    bits kv;
    std::vector<uint8_t> never;
    std::vector<uint16_t> mask;
    std::vector<float> q;
    fixture(form f,unsigned salt):n(f.n),active(f.active),capacity(256*((active+255)/256)),
           kv(capacity*step),never(capacity,1),mask(n*capacity,masked),q(n*hk*heads){
        VALID(n>0 && n<=active && active<capacity && capacity<=1024);
        random gen{9870965717ull+salt};
        for(size_t z=0;z<n;++z){
            for(size_t j=0;j<active;++j){
                bool show=j<active-n+z+1;
                if(salt==1&&j%6==1)show=false;
                if(salt==2)show=((j*19+z*17)%47)<28;
                if(salt==3)show=(j%11!=6)&&(j+z)%8!=2;
                if(!j)show=true;
                if(show){
                    mask[z*capacity+j]=(salt==3&&j&&j%7==1)?uint16_t(0xfbff):uint16_t(0);
                    never[j]=0;
                }
            }
        }
        VALID(!never[0]&&never[active]);
        for(size_t j=0;j<capacity;++j)if(never[j])for(size_t z=0;z<n;++z)VALID(mask[z*capacity+j]==masked);
        for(auto& val:q)val=float(int(gen.next()%16385)-8192)/8192.0f;
        for(size_t j=0;j<active;++j)if(!never[j])row(kv.data()+j*step,gen);
    }
    bits variant(unsigned which)const{
        VALID(which<=6);
        bits data=kv;
        if(which==6){std::fill_n(data.begin(),step,0);return data;}
        if(!which)return data;
        random gen{149003315353ull+(which==3?235691:0)};
        for(size_t j=1;j<capacity;++j){
            if(!never[j])continue;
            auto *p=data.data()+j*step;
            if(which==4){
                // Positive versus negative zero at dequantization.
                for(size_t k=0;k<hk/32;++k)p[k*block+1]=0x80;
            }else if(which!=5||j==active){
                row(p,gen);
                if(which==2)std::fill_n(p,block*(hv/32),uint8_t(0));
            }
        }
        for(size_t j=0;j<capacity;++j)if(!never[j])VALID(!std::memcmp(data.data()+j*step,kv.data()+j*step,step));
        return data;
    }
};
struct delta {
    size_t bits=0,changed=0,front=0,last=0;
    float worst=0;
};
inline delta compare(size_t n,const std::vector<float>& ref,const std::vector<float>& test){
    VALID(test.size()==ref.size()&&ref.size()==n*hv*heads);
    delta d;
    for(size_t i=0;i<ref.size();++i){
        VALID(std::isfinite(ref[i])&&std::isfinite(test[i]));
        if(std::memcmp(&test[i],&ref[i],sizeof(float)))++d.bits;
        if(ref[i]!=test[i]){
            ++d.changed;
            d.front+=i<hv*heads;
            d.last+=i>=(n-1)*hv*heads;
            d.worst=std::max(d.worst,std::abs(ref[i]-test[i]));
        }
    }
    return d;
}
} // namespace sample
