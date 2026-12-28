// SPDX-License-Identifier: MIT
// Use Gufo's real Q6_K GEMV and scatter on synthetic weights. This
// isolates projection and reordering from the two-host transport test.
#include <hip/hip_runtime.h>
#include "ds41_v41.h"
#include "strix_vocab.hpp"
#include <algorithm>
#include <array>
#include <cstddef>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <vector>
namespace sv = strix_vocab;
static void check(bool ok, int line){
    if (!ok) { std::fprintf(stderr,"check failed at %d\n",line); std::exit(2); }
}
#define REQUIRE(expr) check(!!(expr),__LINE__)
#define HIP(expr) REQUIRE((expr)==hipSuccess)
template<class T> struct Buffer {
    T* p{};
    size_t n;
    explicit Buffer(size_t count): n(count) {
        HIP(hipMalloc(reinterpret_cast<void**>(&p),count*sizeof(T)));
    }
    Buffer(const Buffer&)=delete;
    ~Buffer() { HIP(hipFree(p)); }
    void clear() { HIP(hipMemset(p,0xff,n*sizeof(T))); }
};
__global__ void fill_q6(unsigned char* w,unsigned blocks,unsigned seed) {
    const unsigned i=blockDim.x*blockIdx.x+threadIdx.x;
    if(i>=blocks) return;
    auto* out=w+i*210u;
    unsigned state=(i+1)*1664525u+seed;
    for(unsigned j=0;j<208;++j){
        state=state*1664525u+1013904223u;
        out[j]=static_cast<unsigned char>(state>>24);
    }
    // Finite FP16 scale, including exact zeros and negative values.
    out[208]=(i%31u)?static_cast<unsigned char>(state>>16):0;
    out[209]=(i%31u)?static_cast<unsigned char>(0x10u+((i&1u)<<7)):0;
}
static constexpr auto size=sv::max_rows*sv::vocabulary;
static constexpr unsigned guard=127;
static void project(const unsigned char* w,const float* x,float* y,
                    unsigned start,unsigned cols,unsigned n) {
    REQUIRE(ds41_v41_gemv(14,w+std::size_t(start)*sv::row_bytes,
            x,y,cols,sv::dim,0,8,n,sv::dim,cols)==0);
}
static void run(unsigned seed){
    const auto bytes=std::size_t(sv::row_bytes)*sv::vocabulary;
    Buffer<unsigned char> weights(bytes);
    Buffer<float> x(sv::max_rows*sv::dim), scratch(size+2*guard), out(size+2*guard);
    fill_q6<<<(bytes/210+255)/256,256>>>(weights.p,bytes/210,seed);
    HIP(hipGetLastError());
    std::vector<float> input(x.n),ref(size),actual(size+guard*2),part(size);
    for(unsigned i=0;i<x.n;++i)
        input[i]=(static_cast<int>((i*73+seed)%991)-495)*(1.f/512.f);
    HIP(hipMemcpy(x.p,input.data(),x.n*sizeof(float),hipMemcpyHostToDevice));
    auto* joined=scratch.p+guard;
    auto* result=out.p+guard;
    unsigned long long compared=0,projections=0,canaries=0;
    for(unsigned n=2;n<=sv::max_rows;++n){
        const unsigned used=n*sv::vocabulary;
        for(unsigned r=0;r<2;++r){
            const auto cols=r?sv::second:sv::first,offset=r?sv::first:0;
            out.clear();
            project(weights.p,x.p,result,offset,cols,n);
            ++projections;
            HIP(hipMemcpy(part.data(),result,cols*n*sizeof(float),hipMemcpyDeviceToHost));
            for(unsigned row=0;row<n;++row){
                const auto* begin=part.data()+row*cols;
                REQUIRE(std::all_of(begin,begin+cols,[](float v){return std::isfinite(v);}));
                REQUIRE(std::count(begin,begin+cols,0.f)<cols/32);
                std::copy_n(begin,cols,ref.data()+row*sv::vocabulary+offset);
            }
        }
        for(unsigned p=1;p<=4;++p){
            ds41_v41_copy_list list{};
            out.clear();
            scratch.clear();
            unsigned own=0;
            for(unsigned i=0;i<sv::parts(p);++i){
                const auto stripe=sv::piece(p,i);
                for(unsigned r=0;r<2;++r){
                    auto cols=stripe.cols(r);
                    auto* projected=result+own;
                    project(weights.p,x.p,projected,stripe.offset(r),cols,n);
                    ++projections;
                    HIP(hipMemcpy2DAsync(joined+stripe.source(n,0,r),stripe.merged()*sizeof(float),
                                        projected,cols*sizeof(float),cols*sizeof(float),n,
                                        hipMemcpyDeviceToDevice,nullptr));
                    own+=cols*n;
                }
                for(unsigned row=0;row<n;++row)
                    for(unsigned r=0;r<2;++r){
                        REQUIRE(list.count<DS41_V41_COPY_LIST);
                        list.copy[list.count++]={result+stripe.dest(row,r),
                                                 joined+stripe.source(n,row,r),stripe.cols(r)};
                    }
            }
            REQUIRE(own==used);
            out.clear();
            REQUIRE(ds41_v41_copy_many(&list)==0);
            HIP(hipDeviceSynchronize());
            HIP(hipMemcpy(actual.data(),out.p,actual.size()*sizeof(float),hipMemcpyDeviceToHost));
            REQUIRE(std::memcmp(actual.data()+guard,ref.data(),used*sizeof(float))==0);
            compared+=used;
            for(auto* buf:{out.p,scratch.p}){
                for(auto* edge:{buf,buf+guard+used}){
                    std::array<unsigned,guard> values{};
                    HIP(hipMemcpy(values.data(),edge,guard*sizeof(unsigned),hipMemcpyDeviceToHost));
                    for(auto v:values){ REQUIRE(v==0xffffffffu); ++canaries; }
                }
            }
        }
    }
    REQUIRE(compared==7239680ULL && projections==80 && canaries==8128);
    std::printf("seed %u words %llu calls %llu guards %llu\n",seed,compared,projections,canaries);
}
int main(){
    HIP(hipSetDevice(0));
    run(0u);
    run(104729u);
    HIP(hipDeviceSynchronize());
    std::puts("verified");
}
