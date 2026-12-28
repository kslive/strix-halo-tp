// SPDX-License-Identifier: MIT
// A focused benchmark of Gufo's exact Q5_K and IQ4_XS kernels for a two-way FFN split.
// Build with the same wave size and floating-point flags as prefill_quant_gemm.hip.
#include "src/families/qwen/kernels/small_batch_gemm.hpp"
#include <sys/mman.h>
#include <algorithm>
#include <bit>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <stdexcept>
#include <string>
#include <vector>

namespace {
void require(bool ok, const char* message) {
    if (!ok) throw std::runtime_error(message);
}
void check(hipError_t code) {
    if (code != hipSuccess) throw std::runtime_error(hipGetErrorString(code));
}
struct Event {
    hipEvent_t value{};
    Event() { check(hipEventCreate(&value)); }
    ~Event() { (void)hipEventDestroy(value); }
    Event(const Event&) = delete;
};
struct Device {
    float* base{};
    explicit Device(size_t n) { check(hipMalloc(&base,n*sizeof(float))); }
    ~Device() { (void)hipFree(base); }
    Device(const Device&) = delete;
};
#if defined(STRIX_IQ4)
constexpr size_t block=136;
constexpr auto format=gufo::core::GgmlType::kIQ4_XS;
#else
constexpr size_t block=176;
constexpr auto format=gufo::core::GgmlType::kQ5_K;
#endif
constexpr size_t guard = 64;
constexpr unsigned canary = 0xababababu;

struct Weights {
    size_t bytes;
    unsigned char* cpu;
    void* device{};
    explicit Weights(size_t n) : bytes(n), cpu(static_cast<unsigned char*>(
        mmap(nullptr,n,PROT_READ|PROT_WRITE,MAP_PRIVATE|MAP_ANONYMOUS,-1,0))) {
        require(cpu!=MAP_FAILED,"mmap");
        (void)madvise(cpu,n,MADV_HUGEPAGE);
        std::uint64_t state=0x9e3779b97f4a7c15ULL;
        for(size_t i=0;i<n;i+=block) {
            for(size_t j=0;j<block;j+=8) {
                state^=state<<13;state^=state>>7;state^=state<<17;
                std::memcpy(cpu+i+j,&state,8);
            }
            // Exact half scales 2^-8 through 2^-6. Packed 6-bit factors vary.
            cpu[i]=0;cpu[i+1]=static_cast<unsigned char>(28+4*((state>>4)%3));
#if !defined(STRIX_IQ4)
            cpu[i+2]=0;cpu[i+3]=static_cast<unsigned char>(24+4*((state>>9)%3));
#endif
        }
        require(mprotect(cpu,n,PROT_READ)==0,"read-only mapping");
        check(hipHostRegister(cpu,n,hipHostRegisterMapped|hipHostRegisterReadOnly));
        check(hipHostGetDevicePointer(&device,cpu,0));
    }
    ~Weights() { (void)hipHostUnregister(cpu);(void)munmap(cpu,bytes); }
    Weights(const Weights&) = delete;
};

// Independently unpack one coefficient. The reference checks gross scale,
// offset and indexing mistakes. Bitwise checks against production are separate.
#if defined(STRIX_IQ4)
double coefficient(const unsigned char* w,size_t j) {
    constexpr int levels[]={-127,-104,-83,-65,-49,-35,-22,-10,1,13,25,38,53,69,89,113};
    const auto* p=w+block*(j/256);
    int g=(j/32)%8;
    int a=(p[4+g/2]>>(4*(g%2)))&15;
    int b=((p[2]+256*p[3])>>(2*g))&3;
    int q=(p[8+g*16+j%16]>>(4*((j/16)%2)))&15;
    return std::ldexp(double(levels[q])*(a+16*b-32),int(p[1])/4-15);
}
#else
double coefficient(const unsigned char* w, size_t j) {
    const auto* p=w+block*(j/256);
    int lane=int(j%32), group=int((j%256)/32);
    const auto* s=p+4;
    int a=group<4 ? s[group]&63 : (s[4+group]&15)+16*(s[group-4]>>6);
    int b=group<4 ? s[group+4]&63 : (s[4+group]>>4)+16*(s[group]>>6);
    unsigned q=(p[48+32*(group/2)+lane]>>(4*(group&1)))&15;
    q+=16*((p[16+lane]>>group)&1);
    return std::ldexp(double(q)*a,int(p[1])/4-15)-std::ldexp(double(b),int(p[3])/4-15);
}
#endif
void oracle(const unsigned char* w,const float* x,const float* y,size_t m,size_t k,size_t batch) {
    for(size_t t=0;t<batch;++t) {
        for(auto r:{size_t(0),size_t(1),m/3,m/2,m-2,m-1}) {
            double dot=0,mag=0;
            for(size_t j=0;j<k;++j) {
                const double a=coefficient(w+r*(k/256)*block,j)*x[t*k+j];
                dot+=a;mag+=std::abs(a);
            }
            require(std::abs(dot-y[t*m+r])<=0.000002*(1+mag),"FP64 reference");
        }
    }
}

using Run=void(*)(const void*,const float*,float*,size_t,size_t);
struct Case { const char* id; Run run; };
template<unsigned B,unsigned W,unsigned R,unsigned T,unsigned Minimum,unsigned Step=B,bool Short=true>
void launch(const void* weights,const float* x,float* y,size_t m,size_t k) {
    gufo::hip::SmallBatchKQuantExactFp32GEMMKernel<W,B,R,format,
                                                 T,Minimum,1,Short,Step>
        <<<(m+W*R-1)/(W*R),32*W>>>(weights,x,y,m,k);
}
template<unsigned B>
void measure(size_t m,size_t k,int iterations) {
    require(m>=2&&m<32768&&k>=256&&k<=32768&&k%256==0,"shape");
    const size_t weights=m*(k/256)*block, count=m*B;
    const size_t copies=(128u*1024*1024+weights-1)/weights;
    const bool tail=m<1024;
    Weights storage(weights*(tail?1:copies));
    auto* w=static_cast<const unsigned char*>(storage.device);
    std::vector<float> input(k*B),control(count),result(count+2*guard);
    for(size_t i=0;i<input.size();++i)
        input[i]=std::sin(double(i)*0.109)+std::cos(double(i*i%12289)*0.021);
    Device x(input.size()),out(result.size());
    check(hipMemcpy(x.base,input.data(),input.size()*4,hipMemcpyHostToDevice));
    auto* y=out.base+guard;
#if defined(STRIX_IQ4)
    // The control follows RX4's existing Linux path with GUFO_MS_TP_TILED27.
    // Generic 64-bit indexing remains active for the other local shapes.
    Run original=launch<B,16,3,1,12,B,false>;
    if (m==8704 && (B==3 || B==5)) original=launch<B,8,4,2,4>;
    if (m==5120 && (B==5 || B==6 || B==7)) original=launch<B,16,4,2,4>;
    const Case schedule[]={
        {"base",original},
        {"r3",launch<B,16,3,1,12>},
        {"r4",launch<B,16,4,1,4>},
        {"w8r2",launch<B,8,2,1,8>},
        {"w8r3",launch<B,8,3,1,12>},
        {"w8r4",launch<B,8,4,1,4>},
        {"w8r4t2",launch<B,8,4,2,4>},
        {"r4t2",launch<B,16,4,2,4>},
        {"w8r4s1",launch<B,8,4,1,4,1>},
        {"w16r4s1",launch<B,16,4,1,4,1>},
        {"w8r3s1",launch<B,8,3,1,8,1>},
        {"w16r2",launch<B,16,2,1,8>}
    };
#else
    const Case schedule[]={
        {"base",launch<B,16,3,1,12>},
        {"t2",launch<B,16,3,2,12>},
        {"r4",launch<B,16,4,1,4>},
        {"r4t2",launch<B,16,4,2,4>},
        {"w8r3",launch<B,8,3,1,12>},
        {"w8r4",launch<B,8,4,1,4>},
        {"w8r4t2",launch<B,8,4,2,4>},
        {"w8r2",launch<B,8,2,1,12>},
        {"w12r3",launch<B,12,3,1,12>},
        {"w16r4s1",launch<B,16,4,1,4,1>}
    };
#endif
    Event start,stop;
    for(int round=0;round<(tail?1:4);++round) {
        const auto copy=tail?0U:unsigned(round%copies);
        for(size_t i=0;i<std::size(schedule);++i) {
            const auto& c=schedule[round%2?std::size(schedule)-i-1:i];
            if (i==0) {
                schedule[0].run(w+copy*weights,x.base,y,m,k);
                check(hipGetLastError());
                check(hipMemcpy(control.data(),y,count*4,hipMemcpyDeviceToHost));
                oracle(storage.cpu+copy*weights,input.data(),control.data(),m,k,B);
            }
            check(hipMemset(out.base,0xab,result.size()*4));
            c.run(w+copy*weights,x.base,y,m,k);
            check(hipGetLastError());
            check(hipMemcpy(result.data(),out.base,result.size()*4,hipMemcpyDeviceToHost));
            for(size_t j=0;j<guard;++j)
                require(std::bit_cast<unsigned>(result[j])==canary&&
                        std::bit_cast<unsigned>(result[j+guard+count])==canary,"guard");
            for(size_t j=0;j<count;++j)
                require(std::isfinite(result[guard+j])&&
                        std::bit_cast<unsigned>(result[guard+j])==std::bit_cast<unsigned>(control[j]),"bit mismatch");
            if(tail)continue;
            check(hipEventRecord(start.value));
            for(int j=0;j<iterations;++j)
                c.run(w+((j+copy+1)%copies)*weights,x.base,y,m,k);
            check(hipEventRecord(stop.value));
            check(hipEventSynchronize(stop.value));
            float ms=0;check(hipEventElapsedTime(&ms,start.value,stop.value));
            require(ms>0&&std::isfinite(ms),"timing");
            std::printf("%zu %zu %u %d %s %.3f %.3f\n",m,k,B,round,c.id,
                        1000.*ms/iterations,weights*iterations/(1.0e6*ms));
        }
    }
}
template<unsigned B>
void test(int iterations) {
    measure<B>(53,768,iterations);
    measure<B>(8704,5120,iterations);
    measure<B>(5120,8704,iterations);
}
} // namespace
int main(int argc,char** argv) try {
    int it=argc==1?40:std::stoi(argv[1]);
    require(argc<=2&&it>=12&&it<=320,"iterations");
#if defined(STRIX_IQ4)
    test<3>(it);test<5>(it);test<6>(it);test<7>(it);
#else
    test<3>(it);test<4>(it);test<5>(it);
#endif
    check(hipDeviceSynchronize());
    std::puts("verified");
    return 0;
} catch(const std::exception& e) {
    std::fprintf(stderr,"%s\n",e.what());return 1;
}
