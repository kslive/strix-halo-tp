} // namespace qwen4exp_mmq
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <algorithm>
#include <vector>
namespace tests {
using namespace qwen4exp_mmq;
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
template<int T, bool G> static void exercise(int k,int rows,int pad,bool time_it) {
    constexpr int guard = 32;
    constexpr uint32_t poison = 0x7fc01901u;
    const int blocks=k/QK8_0, stride=blocks+pad;
    Buffer<block_q8_0> w(blocks*rows), g(blocks*rows);
    Buffer<block_q8_1> a(stride*T);
    Buffer<float> y(rows*T+2*guard);
    for (auto *b : {&w,&g}) {
        for (auto &z:b->host) {
            z.d=__float2half(scale());
            for(auto &v:z.qs)v=int8_t(int(nextval()>>24)-128);
        }
        b->send();
    }
    for (auto &z:a.host) {
        z.ds=__floats2half2_rn(scale(),scale());
        for(auto &v:z.qs)v=int8_t(int(nextval()>>24)-128);
    }
    a.send();
    auto *gate=G ? g.gpu : nullptr;
    auto *dst=y.gpu+guard;
#if defined(TEST_SWEEP)
    const int modes=(G && k==2048 && rows==256 && stride==64)?10:7;
    auto start=[&](int mode) {
        if (mode==0) {
            mul_mat_vec_q8<T,G,1,false,true><<<rows,32>>>(w.gpu,gate,a.gpu,dst,k,rows,stride);
        } else {
            REQUIRE((TryStrixQ8Rows<T,G>(mode,w.gpu,gate,a.gpu,dst,k,rows,stride,nullptr)));
        }
    };
    for(auto invalid: {0,13,-1})
        REQUIRE((!TryStrixQ8Rows<T,G>(invalid,w.gpu,gate,a.gpu,dst,k,rows,stride,nullptr)));
#else
    const int modes=4;
    auto start=[&](int index) {
        const int mode=index ? 9+index : 0;
        const bool selected=G ? (mode!=11 && k==2048 && rows==256 && stride==64)
                              : (mode!=12 && ((k==256 && rows==8192) ||
                                  (T==4 && k==2048 && (rows==2048 || rows==4608 || rows==6144))));
        const bool launched=TryStrixQ8Rows<T,G>(mode,w.gpu,gate,a.gpu,dst,k,rows,stride,nullptr);
        REQUIRE(launched == (mode>0 && selected));
        if (!launched)
            mul_mat_vec_q8<T,G,1,false,true><<<rows,32>>>(w.gpu,gate,a.gpu,dst,k,rows,stride);
    };
    for(auto invalid: {0,13,-1})
        REQUIRE((!TryStrixQ8Rows<T,G>(invalid,w.gpu,gate,a.gpu,dst,k,rows,stride,nullptr)));
#endif
    REQUIRE((!TryStrixQ8Rows<T,G>(1,w.gpu,gate,a.gpu,dst,k,56,stride,nullptr)));
    REQUIRE((!TryStrixQ8Rows<T,G>(2,w.gpu,gate,a.gpu,dst,k,rows+1,stride,nullptr)));
    REQUIRE((!TryStrixQ8Rows<T,G>(3,w.gpu,gate,a.gpu,dst,k-1,rows,stride,nullptr)));
    REQUIRE((!TryStrixQ8Rows<T,G>(4,w.gpu,gate,a.gpu,dst,k,rows,blocks-1,nullptr)));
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
            if(different) std::printf("DIFF %d %d %d %d %d %llu\n",T,int(G),k,rows,mode,(unsigned long long)different);
        }
    }
    if (!time_it) return;
    hipEvent_t begin,end;
    GPU(hipEventCreate(&begin));GPU(hipEventCreate(&end));
    std::vector<float> us[10];
    constexpr int repeat=32;
    for (int r=0;r<2*modes+1;++r) {
        for(int p=0;p<modes;++p) {
            const int mode=(r+3*p)%modes;
            for (int i=0;i<4;++i)start(mode);
            GPU(hipEventRecord(begin));
            for (int i=0;i<repeat;++i)start(mode);
            GPU(hipEventRecord(end));
            GPU(hipGetLastError());GPU(hipEventSynchronize(end));
            float ms=0;GPU(hipEventElapsedTime(&ms,begin,end));
            REQUIRE(ms>0);us[mode].push_back(ms*1000.f/repeat);
        }
    }
    std::printf("MEDIAN_US %d %d %d %d",T,int(G),k,rows);
    for(int i=0;i<modes;++i) { auto &v=us[i]; std::sort(v.begin(),v.end());std::printf(" %.5f",v[modes]); }
    std::printf("\n");std::fflush(stdout);
    GPU(hipEventDestroy(begin));GPU(hipEventDestroy(end));
}
template<int T, bool G> static void suite() {
    exercise<T,G>(32,64,3,false);
    exercise<T,G>(352,72,5,false);
    if constexpr (G) {
        exercise<T,G>(2048,256,0,true);
        exercise<T,G>(2048,256,1,false);
    } else {
        exercise<T,G>(2048,6144,0,true);
        exercise<T,G>(2048,4608,0,true);
        exercise<T,G>(2048,2048,0,true);
        exercise<T,G>(256,2048,0,true);
        exercise<T,G>(256,8192,0,true);
    }
}
} // namespace tests
int main() {
    using namespace tests;
    int device=0; GPU(hipGetDevice(&device));
    hipDeviceProp_t prop{}; GPU(hipGetDeviceProperties(&prop,device));
    REQUIRE(!std::strncmp(prop.gcnArchName,"gfx1151",7) && prop.warpSize==32);
    suite<2,false>();suite<2,true>();suite<3,false>();suite<3,true>();suite<4,false>();suite<4,true>();
    GPU(hipDeviceSynchronize());
    std::printf("CHECK %u %llu %llu\n",trials,(unsigned long long)comparisons,(unsigned long long)errors);
    return errors ? 1 : 0;
}
