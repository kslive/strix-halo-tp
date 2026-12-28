// SPDX-License-Identifier: MIT
// Link to Gufo's original ds41_gemv.hip.cpp.o. No weights or user requests.
#include <algorithm>
#include <array>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <vector>
#include "ds41_v41.h"
#include <hip/hip_runtime.h>
#include "strix_overlap.hip.cpp"
extern "C" void ds41_v41_bridge(uint64_t) {}
namespace bench {
using u8=std::uint8_t;
using u32=std::uint32_t;
namespace so=strix_overlap;
[[noreturn]] void stop(const char* note,int line) {
    std::fprintf(stderr,"check failed at %d: %s\n",line,note);
    std::exit(2);
}
#define CHECK(x) do { if(!(x)) stop(#x,__LINE__); } while(false)
#define GPU(x) do { const auto h_=(x);if(h_!=hipSuccess)stop(hipGetErrorString(h_),__LINE__); }while(false)

template<class T> struct Device {
    T* p{};
    explicit Device(size_t n) { GPU(hipMalloc(&p,n*sizeof(T))); }
    Device(const Device&)=delete;
    ~Device(){GPU(hipFree(p));}
};
__host__ __device__ u32 mix(u32 x){
    x^=x>>16; x*=0x7feb352du; x^=x>>15; x*=0x846ca68bu; return x^(x>>16);
}
__global__ void init(u8* w,u32 size,u32 seed) {
    const auto i=blockDim.x*blockIdx.x+threadIdx.x;
    if(i>=size)return;
    const auto v=mix(i+seed);
    w[i]=i%34==1?u8(0x10+(v%19)):u8(v);
}

// The device reports offsets into one synthetic buffer. The host checks
// them independently of the address calculation used by the hint.
__global__ void offsets(so::Read r,const u8* begin,u32* out,u32 count) {
    u32 j=blockDim.x*blockIdx.x+threadIdx.x;
    if(j>=count)return;
    const auto* p=so::lookup(r,j*4);
    out[j]=p?u32(p-begin):UINT32_MAX;
}
void run(u32 seed) {
    constexpr u32 m=2560,k=8192,matrices=8,bytes=m*(k/32)*34;
    constexpr u32 slots=36,pitch=128*1024,block=1024*1024;
    Device<u8> weights(matrices*bytes);
    Device<float> x(6*k), y(6*m);
    Device<std::int32_t> ids(slots);
    Device<u32> actual((10*block)/4+2);
    for(u32 t=0;t<matrices;++t)
        init<<<(bytes+255)/256,256>>>(weights.p+t*bytes,bytes,seed+117*t);
    GPU(hipGetLastError());
    std::vector<float> hx(k*6);
    for(u32 j=0;j<hx.size();++j)hx[j]=(int(mix(j+seed)%32767)-16383)/8192.f;
    GPU(hipMemcpy(x.p,hx.data(),hx.size()*sizeof(float),hipMemcpyHostToDevice));
    std::array<std::int32_t,slots> route{};
    constexpr std::int32_t sample[]={7,1,1,-1,8,2,INT32_MIN,4,0,INT32_MAX,6,3};
    for(u32 j=0;j<slots;++j)route[j]=sample[j%12];
    GPU(hipMemcpy(ids.p,route.data(),sizeof(route),hipMemcpyHostToDevice));
    std::uint64_t* host{};
    void* device{};
    GPU(hipHostMalloc(reinterpret_cast<void**>(&host),sizeof(*host),hipHostMallocMapped|hipHostMallocCoherent));
    GPU(hipHostGetDevicePointer(&device,host,0));
    const auto* flag=static_cast<const std::uint64_t*>(device);
    auto gemv=[&](u32 n,u32 index) {
        std::vector<u32> output(n*m);
        GPU(hipMemset(y.p,0xff,n*m*sizeof(float)));
        CHECK(!ds41_v41_gemv(8,weights.p+index*bytes,x.p,y.p,m,k,m,8,n,k,m));
        GPU(hipMemcpy(output.data(),y.p,output.size()*sizeof(float),hipMemcpyDeviceToHost));
        for(auto w:output)CHECK((w&0x7f800000u)!=0x7f800000u);
        return output;
    };
    unsigned long long addresses=0,words=0,checks=0;
    for(u32 n=1;n<=6;++n) {
        const auto golden=gemv(n,0);
        const auto other=gemv(n,2);
        for(unsigned mode=1;mode<=9;++mode) {
            const char arg[]={char('0'+mode),0};
            const auto policy=so::decode(arg);
            const auto site=(policy.mask&so::routed)?so::routed:
                         (policy.mask&so::output)?so::output:so::shared;
            const auto limit=so::budget(policy,site,n,true,true);
            CHECK(limit>0);
            so::Read r{};
            r.a=so::prefix(weights.p,block/2,limit);
            r.b=so::prefix(weights.p+bytes,block,limit-r.a.bytes);
            if(policy.experts)so::extend(r,weights.p+2*bytes,pitch*matrices,ids.p,matrices,6*n,limit);
            const auto len=std::min<std::size_t>(limit,block+block/2+(policy.experts?6*n*pitch:0));
            CHECK(r.total()==len);
            if(mode==1 || mode==7 || mode==9){
                const u32 count=u32(len/4)+2;
                offsets<<<(count+255)/256,256>>>(r,weights.p,actual.p,count);
                GPU(hipGetLastError());
                std::vector<u32> got(count);
                GPU(hipMemcpy(got.data(),actual.p,count*sizeof(u32),hipMemcpyDeviceToHost));
                for(u32 j=0;j<count;++j) {
                    const u32 off=4*j;
                    u32 want=UINT32_MAX;
                    if(off<len) {
                        if(off<block/2)want=off;
                        else if(off<block+block/2)want=bytes+off-block/2;
                        else {
                            const u32 delta=off-block-block/2;
                            CHECK(delta/pitch<6*n);
                            const auto expert=route[delta/pitch];
                            if(expert>=0&&u32(expert)<matrices)
                                want=2*bytes+pitch*u32(expert)+delta%pitch;
                        }
                    }
                    CHECK(got[j]==want);
                    ++addresses;
                }
            }
            // Both sides of the stop condition, with a value above 32 bits.
            for(unsigned ready=0;ready<2;++ready) {
                constexpr std::uint64_t next=(std::uint64_t(1)<<35)+1;
                *host=next-1+ready;
                CHECK(so::enqueue(r,policy,flag,next));
                GPU(hipDeviceSynchronize());
                CHECK(*host==next-1+ready);
                CHECK(gemv(n,0)==golden);
                CHECK(gemv(n,2)==other);
                words+=2*n*m;
                checks+=2;
            }
        }
    }
    GPU(hipHostFree(host));
    std::printf("addresses %llu gemv %llu checked %llu mismatches 0\n",addresses,checks,words);
}
}
int main(int argc,char** argv){
    bench::run(argc>3?std::strtoul(argv[3],nullptr,10):37u);
    return 0;
}
