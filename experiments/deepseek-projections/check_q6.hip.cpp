// SPDX-License-Identifier: MIT
// Link to Gufo's original ds41_gemv.hip.cpp.o. No weights or user requests.
#include <algorithm>
#include <array>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <vector>
#include "ds41_v41.h"
#include "strix_q6.hpp"
extern "C" void ds41_v41_bridge(uint64_t) {}
namespace bench {
using namespace strix_q6;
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
    w[i]=i%210==209?u8(0x10+(v%19)):u8(v);
}
enum Mode{base,adj,linear,pad,tile,prefetch,linear2,tile2,adj128,linear128,tile128,end_mode};
const char* names[]={"base","adj","lin","pad","tile","raw2","lin2","tile2","adj128","lin128","tile128"};
struct Shape{u32 m,k,g;};
const Shape shapes[]={{4096,4096,1024},{2560,8192,2560},{16384,1280,16384}};
struct Runner {
    Shape shape;
    const u32 m,k,group,xs,ys,sw,bytes,copies;
    u32 index{};
    Device<u8> original,aligned,tiled;
    Device<float> x,y;
    Runner(Shape a,int seed,u32 copies_):shape(a),m(a.m),k(a.k),group(a.g),xs(k*(m/group)),ys(m),
        sw(k<=2304?2:8),bytes(m*(k/256)*210),copies(copies_),original(copies*bytes),aligned(copies*bytes),tiled(copies*bytes),x(6*xs),y(6*ys) {
        for(u32 t=0;t<copies;++t) init<<<(bytes+255)/256,256>>>(original.p+t*bytes,bytes,seed+117*t);
        GPU(hipGetLastError());
        const u32 chunks=bytes/210,blocks=k/256;
        for(u32 t=0;t<copies;++t){
            reorder<1><<<(chunks+255)/256,256>>>(original.p+t*bytes,aligned.p+t*bytes,chunks,blocks);
            reorder<2><<<(chunks+255)/256,256>>>(original.p+t*bytes,tiled.p+t*bytes,chunks,blocks);
        }
        GPU(hipGetLastError());
        std::vector<float> hx(xs*6);
        for(u32 j=0;j<hx.size();++j)hx[j]=(int(mix(j+seed)%32767)-16383)/8192.f;
        GPU(hipMemcpy(x.p,hx.data(),hx.size()*sizeof(float),hipMemcpyHostToDevice));
    }
    template<int N,int S> void test(int mode) {
        Projection p{original.p+index*bytes,x.p,y.p,m,k,group,xs,ys};
        switch(mode){
        case adj:p.launch<N,S,0,false>();break;
        case linear:p.launch<N,S,0,true>();break;
        case pad:p.src=aligned.p+index*bytes;p.launch<N,S,1,true>();break;
        case tile:p.src=tiled.p+index*bytes;p.launch<N,S,2,false>();break;
        case prefetch:p.launch<N,S,0,false,2>();break;
        case linear2:p.src=aligned.p+index*bytes;p.launch<N,S,1,true,2>();break;
        case tile2:p.src=tiled.p+index*bytes;p.launch<N,S,2,false,2>();break;
        case adj128:p.launch<N,S,0,false,1,128>();break;
        case linear128:p.src=aligned.p+index*bytes;p.launch<N,S,1,true,1,128>();break;
        case tile128:p.src=tiled.p+index*bytes;p.launch<N,S,2,false,1,128>();break;
        default:stop("mode",__LINE__);
        }
    }
    template<int N> void call(int mode) {
        if(mode==base) {
            CHECK(!ds41_v41_gemv(14,original.p+index*bytes,x.p,y.p,m,k,group,sw,N,xs,ys));
        } else {
            if(sw==2)test<N,2>(mode);
            else test<N,8>(mode);
            GPU(hipGetLastError());
        }
    }
    template<int N> uint64_t run(int passes,int loops,int seed) {
        std::vector<u32> ref(m*N),v(m*N);
        std::array<bool,end_mode> ok{};
        int failures=0;
        for(index=0;index<copies;++index)for(int j=0;j<end_mode;++j){
            GPU(hipMemset(y.p,0xff,v.size()*sizeof(float)));
            call<N>(j);
            GPU(hipMemcpy(v.data(),y.p,v.size()*sizeof(float),hipMemcpyDeviceToHost));
            for(auto w:v)CHECK((w&0x7f800000u)!=0x7f800000u);
            if(!j)ref=v;
            ok[j]=(ref==v);
            if(!ok[j]){
                auto r=std::mismatch(v.begin(),v.end(),ref.begin());
                std::printf("mismatch %u %u %d %s %zu %08x %08x\n",m,k,N,names[j],size_t(r.first-v.begin()),*r.first,*r.second);
                ++failures;
            }
        }
        index=0;
        hipEvent_t a,b;
        GPU(hipEventCreate(&a));GPU(hipEventCreate(&b));
        for(int j=0;j<end_mode;++j)if(ok[j])call<N>(j);
        GPU(hipDeviceSynchronize());
        for(int r=0;r<passes;++r){
            std::array<float,end_mode> elapsed{};
            for(int i=0;i<end_mode;++i){
                index=0;
                const int j=(seed+N+3*r+(r%2?i:end_mode-i-1))%end_mode;
                if(!ok[j])continue;
                GPU(hipEventRecord(a,nullptr));
                for(int l=0;l<loops;++l){index=u32(l)%copies;call<N>(j);}
                GPU(hipEventRecord(b,nullptr));GPU(hipEventSynchronize(b));
                float ms=0;GPU(hipEventElapsedTime(&ms,a,b));
                elapsed[j]=ms*1000.f/loops;
            }
            std::printf("time %u %u %d %d %d",m,k,N,seed,r);
            for(float val:elapsed)std::printf(" %.3f",double(val));
            std::putchar('\n');
        }
        std::fflush(stdout);
        GPU(hipEventDestroy(a));GPU(hipEventDestroy(b));
        return (uint64_t(failures)<<40)+v.size()*(end_mode-1)*copies;
    }
    uint64_t suite(int passes,int loops,int seed){
        uint64_t c=0;
        c+=run<2>(passes,loops,seed);c+=run<6>(passes,loops,seed);
        c+=run<1>(passes,loops,seed);c+=run<3>(passes,loops,seed);
        c+=run<5>(passes,loops,seed);c+=run<4>(passes,loops,seed);
        return c;
    }
};
}
int main(int argc,char** argv){
    using namespace bench;
    int passes=argc>1?std::atoi(argv[1]):9;
    int loops=argc>2?std::atoi(argv[2]):20;
    int seed=argc>3?std::atoi(argv[3]):37;
    int copies=argc>4?std::atoi(argv[4]):8;
    CHECK(copies==1||copies==8);
    CHECK(passes>=1&&passes<=21&&loops>=1&&loops<=64&&seed>0&&seed<=99999);
    hipDeviceProp_t prop{};GPU(hipGetDeviceProperties(&prop,0));
    CHECK(!std::strncmp(prop.gcnArchName,"gfx1151",7));
    std::printf("gfx1151 %d %d",passes,loops);
    for(auto name:names)std::printf(" %s",name);
    std::putchar('\n');
    uint64_t total=0;
    for(int q=0;q<3;++q){
        Runner t(shapes[(q+seed)%3],seed,u32(copies));
        total+=t.suite(passes,loops,seed);
    }
    std::printf("checked %llu mismatches %llu\n",
            (unsigned long long)(total&((1ULL<<40)-1)),(unsigned long long)(total>>40));
    return (total>>40)?3:0;
}
