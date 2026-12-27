#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <algorithm>
#include <vector>
namespace tests {

#define REQUIRE(c) do { if (!(c)) { std::fprintf(stderr, "failed line %d\n", __LINE__); std::exit(2); } } while (0)
#define GPU(c) do { auto status = (c); if (status != hipSuccess) { std::fprintf(stderr, "HIP %d at line %d\n", int(status), __LINE__); std::exit(3); } } while (0)

static uint32_t state = 0x05118060u;
static uint32_t nextval() {
    state = state * 1664525u + 1013904223u;
    return state;
}
static float scale() {
    return float(int(nextval() >> 21) - 1024) * 0.0000063f;
}
template<class T> struct Buffer {
    std::vector<T> host;
    T *gpu = nullptr;
    explicit Buffer(size_t n) : host(n) { GPU(hipMalloc(reinterpret_cast<void **>(&gpu), n*sizeof(T))); }
    Buffer(const Buffer&) = delete;
    ~Buffer() { GPU(hipFree(gpu)); }
    void send() { GPU(hipMemcpy(gpu,host.data(),host.size()*sizeof(T),hipMemcpyHostToDevice)); }
    void receive() { GPU(hipMemcpy(host.data(),gpu,host.size()*sizeof(T),hipMemcpyDeviceToHost)); }
};
static uint64_t comparisons = 0;
static uint64_t errors = 0;
static unsigned trials = 0;
template<int T> static void exercise(int k, int rows, int ring) {
#ifdef TEST_SWEEP
    constexpr int guard=32, modes=7;
#else
    constexpr int guard=32, modes=4;
#endif
    constexpr uint32_t poison=0x7fc01901u;
    const int blocks=k/256, stride=k/32;
    REQUIRE(ring == 1 || ring == 4);
    Buffer<block_q6_K> w(size_t(rows)*blocks*ring);
    Buffer<block_q8_1> a(stride*T);
    Buffer<float> y(rows*T+2*guard);
    for(auto &z:w.host) {
        z.d=__float2half(scale());
        for(auto &v:z.ql)v=uint8_t(nextval()>>24);
        for(auto &v:z.qh)v=uint8_t(nextval()>>24);
        for(auto &v:z.scales)v=int8_t(int(nextval()>>24)-128);
    }
    w.send();
    for(auto &z:a.host) {
        z.ds=__floats2half2_rn(scale(),scale());
        for(auto &v:z.qs)v=int8_t(int(nextval()>>24)-128);
    }
    a.send();
    auto *dst=y.gpu+guard;
    const auto one=init_fastdiv_values(1);
    auto start=[&](int mode, int j=0) {
        auto *weight=w.gpu+size_t(j)*blocks*rows;
#ifdef TEST_SWEEP
        if(!mode) {
            ds4_ggml_hip_mm_fusion_args_device fusion={};
            mul_mat_vec_q<GGML_TYPE_Q6_K,T,false,false><<<rows,32>>>(
                weight,a.gpu,nullptr,fusion,dst,k,make_uint3(0,0,0),blocks,stride,rows,
                one,0,T*stride,0,one,0,0,0,0);
        } else {
            REQUIRE((TryStrixQ6<T>(mode,weight,a.gpu,dst,k,rows,nullptr)));
        }
    };
    for(int mode:{0,7,-1})
        REQUIRE((!TryStrixQ6<T>(mode,w.gpu,a.gpu,dst,k,rows,nullptr)));
    REQUIRE((!TryStrixQ6<T>(1,w.gpu,a.gpu,dst,k-1,rows,nullptr)));
    REQUIRE((!TryStrixQ6<T>(2,w.gpu,a.gpu,dst,k,rows+1,nullptr)));
#else
        const bool pair = rows == 2048 || k == 12288;
        const bool matched = mode == 1 || (mode == 2 && !pair) || (mode == 3 && pair);
        const bool ran = StrixGlmQ6(mode, weight, a.gpu, dst, k, rows, T, nullptr);
        REQUIRE(matched == ran);
        if (!ran) {
            ds4_ggml_hip_mm_fusion_args_device fusion={};
            mul_mat_vec_q<GGML_TYPE_Q6_K,T,false,false><<<rows,32>>>(
                weight,a.gpu,nullptr,fusion,dst,k,make_uint3(0,0,0),blocks,stride,rows,
                one,0,T*stride,0,one,0,0,0,0);
        }
    };
    for(int mode:{0,4,-1})
        REQUIRE((!StrixGlmQ6(mode,w.gpu,a.gpu,dst,k,rows,T,nullptr)));
    for(int tokens:{1,5,7,8})
        REQUIRE((!StrixGlmQ6(1,w.gpu,a.gpu,dst,k,rows,tokens,nullptr)));
    REQUIRE((!StrixGlmQ6(1,w.gpu,a.gpu,dst,k-1,rows,T,nullptr)));
    REQUIRE((!StrixGlmQ6(1,w.gpu,a.gpu,dst,k,rows+1,T,nullptr)));
#endif
    std::vector<float> control;
    for (int mode=0;mode<modes;++mode) {
        for (float &v:y.host) std::memcpy(&v,&poison,sizeof(v));
        y.send();
        start(mode);
        GPU(hipGetLastError());
        GPU(hipDeviceSynchronize());
        y.receive();
        uint64_t different=0;
        for (int i=0;i<int(y.host.size());++i) {
            uint32_t bits=0;
            std::memcpy(&bits,&y.host[i],sizeof(bits));
            if (i<guard || i>=guard+T*rows) { REQUIRE(bits==poison);continue; }
            REQUIRE((bits & 0x7f800000u)!=0x7f800000u);
            if (mode && std::memcmp(&control[i],&y.host[i],4)) ++different;
        }
        if (!mode) control=y.host;
        else {
            ++trials;comparisons+=T*rows;errors+=different;
            if(different) std::printf("DIFF %d %d %d %d %d %llu\n",T,ring,k,rows,mode,(unsigned long long)different);
        }
    }
    if (errors) return;
    hipEvent_t begin,end;
    GPU(hipEventCreate(&begin));GPU(hipEventCreate(&end));
    std::vector<float> us[10];
    constexpr int repeat=12;
    for (int r=0;r<2*modes+1;++r) {
        for(int p=0;p<modes;++p) {
            const int mode=(r+3*p)%modes;
            for (int i=0;i<ring;++i)start(mode, i);
            GPU(hipEventRecord(begin));
            for (int i=0;i<repeat;++i)start(mode, i % ring);
            GPU(hipEventRecord(end));
            GPU(hipGetLastError());GPU(hipEventSynchronize(end));
            float ms=0;GPU(hipEventElapsedTime(&ms,begin,end));
            REQUIRE(ms>0);us[mode].push_back(ms*1000.f/repeat);
        }
    }
    std::printf("MEDIAN_US %d %d %d %d",T,ring,k,rows);
    for(int i=0;i<modes;++i) { auto &v=us[i]; std::sort(v.begin(),v.end());std::printf(" %.5f",v[modes]); }
    std::printf("\n");std::fflush(stdout);
    GPU(hipEventDestroy(begin));GPU(hipEventDestroy(end));
}
template<int T> static void suite() {
    exercise<T>(4096,4096,1);
    exercise<T>(4096,4096,4);
    exercise<T>(4096,2048,4);
    exercise<T>(8192,2048,4);
    exercise<T>(8192,4096,4);
    exercise<T>(2048,4096,4);
    exercise<T>(4096,6144,4);
    exercise<T>(12288,4096,1);
}
} // namespace tests
int main() {
    using namespace tests;
    int device=0; GPU(hipGetDevice(&device));
    hipDeviceProp_t prop{}; GPU(hipGetDeviceProperties(&prop,device));
    REQUIRE(!std::strncmp(prop.gcnArchName,"gfx1151",7) && prop.warpSize==32);
    suite<2>();suite<3>();suite<4>();suite<6>();
    GPU(hipDeviceSynchronize());
    std::printf("CHECK %u %llu %llu\n",trials,(unsigned long long)comparisons,(unsigned long long)errors);
    return errors ? 1 : 0;
}
