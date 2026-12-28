// SPDX-License-Identifier: MIT
#include <hip/hip_runtime.h>
#include "strix_batch.hpp"
#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstdint>
#include <vector>

// Built in a separate translation unit with the original kernels.
static int launch_ok(const char*) {
    return hipGetLastError()==hipSuccess?0:1;
}
#include "strix_reference.inc"

namespace {
void require(bool ok,const char* why) {
    if(!ok){ std::fprintf(stderr,"sample test failed (%s)\n",why);std::exit(1); }
}
void check(hipError_t code) {require(code==hipSuccess,hipGetErrorString(code));}
template<class T> struct Device {
    T* p{};
    explicit Device(size_t n) { check(hipMalloc(reinterpret_cast<void**>(&p),n*sizeof(T))); }
    ~Device() { check(hipFree(p)); }
    void upload(const T* in,size_t n) { check(hipMemcpy(p,in,n*sizeof(T),hipMemcpyHostToDevice)); }
    Device(const Device&)=delete;
};
using Proposal=ds41_v41_proposal;
using Row=ds41_v41_sample_result;
using Results=std::array<Row,strix_batch::max_rows>;
using Clock=std::chrono::steady_clock;
bool equal(Row x,Row y) {
    return x.token==y.token && x.accepted==y.accepted && x.uniforms==y.uniforms &&
           x.degenerate==y.degenerate && x.argmax==y.argmax;
}
uint32_t mix(uint32_t x) {
    x^=x>>16; x*=0x7feb352du; x^=x>>15; x*=0x846ca68bu;return x^(x>>16);
}
} // namespace

int main() {
    constexpr uint32_t cap=129280,h=strix_batch::max_rows;
    constexpr size_t pad=256;
    Device<float> logits(cap*h);
    Device<Proposal> q(h-1);
    Device<unsigned char> original(DS41_V41_SAMPLE_SCRATCH_BYTES);
    Device<unsigned char> batch(strix_batch::workspace+2*pad);
    check(hipMemset(batch.p,0x5a,strix_batch::workspace+2*pad));
    auto* out=batch.p+pad;
    Results ref{},result{};
    std::array<Proposal,h-1> host{};
    strix_batch::Uniforms draws{};
    size_t pairs=0,rows=0,accepted=0,degenerate=0,rejected=0;
    for(uint32_t n:{2048u,8191u,cap}) {
        std::vector<float> x(n*h);
        for(uint32_t it=0;it<48;++it) {
            for(uint32_t j=0;j<h;++j) {
                auto p=x.data()+size_t(j)*n;
                const uint32_t seed=it*349+j*7879;
                for(uint32_t i=0;i<n;++i)
                    p[i]=static_cast<float>(static_cast<int>(mix(seed+i)%4096)-2048)/512.F;
                const auto pick=mix(seed+11)%n;
                if(it%8==0)std::fill(p,p+n,0.F);
                if(it%8==1||it%8==2)p[pick]=15.F;
                if(it%8==3){std::fill(p,p+n,-INFINITY);p[pick]=0.F;}
                if(it%8==4){p[pick]=NAN;p[(pick+143)%n]=INFINITY;}
                if(it%8==5)std::fill(p,p+n,-INFINITY);
                if(it%8==6){p[pick]=10.F;p[(pick+77)%n]=10.F;}
                if(j<h-1){
                    auto& r=host[j];r={};
                    r.size=it%9==0?1u:it%2?8u:2u;
                    for(uint32_t k=0;k<r.size;++k){
                        r.ids[k]=static_cast<int32_t>((pick+127*k)%n);
                        r.masses[k]=(1u<<24)/r.size;
                    }
                    r.token=r.ids[it%5?0:r.size-1];
                }
            }
            logits.upload(x.data(),x.size());q.upload(host.data(),host.size());
            for(uint32_t i=0;i<=h;++i)draws.values[i]=
                  it%10==0?0.:it%10==1?std::nextafter(1.,0.):mix(it*593+i)/4294967296.;
            const float temperature=it%3==0?0.25F:it%3==1?1.F:2.F;
            for(uint32_t m=2;m<=h;++m)for(bool bonus:{false,true}) {
                if(!bonus && m==h)continue;
                for(uint32_t j=0;j<m;++j) {
                    auto* proposal=bonus&&j+1==m?nullptr:q.p+j;
                    require(!ds41_v41_sample_row(logits.p+size_t(j)*n,n,proposal,nullptr,temperature,
                                                 draws.values[j],draws.values[j+1],original.p,&ref[j]),
                            "reference");
                }
                result={};
                require(!strix_batch::select(logits.p,n,q.p,m,bonus,temperature,draws,out,result.data()),"batch");
                for(uint32_t j=0;j<m;++j) {
                    require(equal(ref[j],result[j]),"mismatched token, RNG consumption, fallback or argmax");
                    ++rows; accepted+=result[j].accepted!=0;
                    degenerate+=result[j].degenerate!=0;
                    rejected+=result[j].uniforms==2;
                }
                ++pairs;
            }
        }
    }
    for(uint32_t n:{0u,1u,h+1})require(strix_batch::select(logits.p,cap,q.p,n,true,1.F,draws,out,result.data())!=0,
                                      "invalid row count");
    require(strix_batch::select(logits.p,cap,q.p,h,false,1.F,draws,out,result.data())!=0,"excess proposals");
    require(strix_batch::select(logits.p,cap,q.p,2,true,0.F,draws,out,result.data())!=0,"zero temperature");
    for(auto offset:{size_t(0),pad+strix_batch::workspace}){
        unsigned char bytes[pad];
        check(hipMemcpy(bytes,batch.p+offset,pad,hipMemcpyDeviceToHost));
        for(auto byte:bytes)require(byte==0x5a,"workspace overwrite");
    }
    require(accepted>0&&rejected>0&&degenerate>0,"missing branch");
    std::printf("matched batches=%zu rows=%zu accepted=%zu residual=%zu fallback=%zu\n",
                pairs,rows,accepted,rejected,degenerate);

    // Time only the calls, with full-size resident logits. Decoding can
    // terminate before the last row, unlike this full-block timing.
    for(uint32_t n:{2u,3u,4u,5u,6u}) {
        std::array<std::vector<double>,2> ticks;
        for(unsigned iteration=0;iteration<104;++iteration)for(unsigned pass=0;pass<2;++pass){
            const auto idx=(pass+iteration)%2;
            auto start=Clock::now();
            if(idx){
                require(!strix_batch::select(logits.p,cap,q.p,n,true,1.F,draws,out,result.data()),"timed batch");
            }else{
                for(uint32_t j=0;j<n;++j)require(!ds41_v41_sample_row(logits.p+size_t(j)*cap,cap,
                    j+1==n?nullptr:q.p+j,nullptr,1.F,draws.values[j],draws.values[j+1],original.p,&ref[j]),
                    "timed reference");
            }
            if(iteration>=4)ticks[idx].push_back(std::chrono::duration<double,std::micro>(Clock::now()-start).count());
            if(pass==1)for(uint32_t j=0;j<n;++j)require(equal(ref[j],result[j]),"timed sample");
        }
        auto med=[](auto& v){std::sort(v.begin(),v.end());return (v[49]+v[50])*.5;};
        std::printf("rows=%u scalar_us=%.2f batch_us=%.2f\n",n,med(ticks[0]),med(ticks[1]));
    }
}
