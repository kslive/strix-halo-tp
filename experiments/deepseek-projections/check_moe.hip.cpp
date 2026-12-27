// SPDX-License-Identifier: MIT
// Build as a single HIP translation unit against the unmodified Gufo source.
#include <algorithm>
#include <array>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <vector>
#include "formats.hpp"
#include "strix_moe.hpp"
#include "strix_groups.hpp"

extern "C" void ds41_v41_bridge(uint64_t) {}
namespace probe {
[[noreturn]] void fail(const char* label, int line) {
    std::fprintf(stderr, "check failed at %d: %s\n", line, label);
    std::exit(2);
}
#define REQUIRE(expr) do { if (!(expr)) fail(#expr, __LINE__); } while (false)
#define HIP_OK(expr) do { const auto h_ = (expr); if (h_ != hipSuccess) fail(hipGetErrorString(h_), __LINE__); } while (false)

template <class T> struct Buffer {
    T* p{};
    explicit Buffer(size_t n) { HIP_OK(hipMalloc(&p, n * sizeof(T))); }
    Buffer(const Buffer&) = delete;
    Buffer& operator=(const Buffer&) = delete;
    ~Buffer() { HIP_OK(hipFree(p)); }
    void set(const std::vector<T>& src) {
        HIP_OK(hipMemcpy(p, src.data(), sizeof(T) * src.size(), hipMemcpyHostToDevice));
    }
};
__host__ __device__ uint32_t mix(uint32_t x) {
    x ^= x >> 16;
    x *= 0x7feb352du;
    x ^= x >> 15;
    x *= 0x846ca68bu;
    return x ^ (x >> 16);
}
__global__ void fill(uint8_t* w, uint32_t size, uint32_t bytes, uint32_t seed) {
    const uint32_t i = blockIdx.x * blockDim.x + threadIdx.x;
    if (i >= size) return;
    const auto b = static_cast<uint8_t>(mix(i + seed));
    const auto off = i % bytes;
    if (bytes == 136) w[i] = i % 17 == 0 ? 118u : b;
    else w[i] = off == 0 ? 0x19 : (off == 1 ? 0x14 : b);
}
constexpr int top = 6, max_tokens = 6, capacity = top * max_tokens;
constexpr int ints = DS41_V41_EXPERT_PLAN_INTS(capacity);
static_assert(ints == 1 + capacity * (1 + kPlanGroup));

std::vector<int32_t> routes(int tokens, int pattern) {
    std::vector<int32_t> v;
    for (int t = 0; t < tokens; ++t) {
        for (int c = 0; c < top; ++c) {
            int id = top * t + c;
            if (pattern == 1) {
                if (c == 0) id = 0;
                if (c == 1 || c == 2) id = (t / 2) * top + c;
            } else if (pattern == 2 && c < 4) id = c;
            else if (pattern == 3) id = c;
            else if (pattern == 4 && c == 1) id = -1;
            else if (pattern == 5 && c < 5) id = -1;
            v.push_back((id < 0) ? id : (13 * id + 7) % capacity);
        }
        std::rotate(v.end() - top, v.end() - top + t, v.end());
    }
    return v;
}

void check_groups(const std::vector<int32_t>& ids, const int32_t* d, int cap) {
    std::array<int32_t, ints> z{};
    HIP_OK(hipMemcpy(z.data(), d, sizeof(z), hipMemcpyDeviceToHost));
    std::array<int, capacity> seen{};
    const int n = static_cast<int>(ids.size());
    REQUIRE(z[0] > 0 && z[0] <= n);
    int last_head = -1;
    for (int j = 0; j < z[0]; ++j) {
        auto* g = z.data() + 1 + j * kPlanGroup;
        REQUIRE(g[1] > 0 && g[1] <= cap && g[2] > last_head);
        last_head = g[2];
        for (int k = 0; k < g[1]; ++k) {
            const int s = g[2 + k];
            REQUIRE(s >= 0 && s < n && ids[s] == g[0]);
            REQUIRE(k == 0 || s > g[1 + k]);
            REQUIRE(++seen[s] == 1);
            REQUIRE(std::count(ids.begin(), ids.begin() + s, ids[s]) % cap == k);
        }
    }
    for (int j = 0; j < n; ++j) {
        REQUIRE(seen[j] == 1);
        const auto id = ids[j];
        const bool many = std::count(ids.begin(), ids.end(), id) > 1;
        REQUIRE(z[1 + n * kPlanGroup + j] == (id < 0 || !many ? id : kSkipSlot));
    }
}
enum Mode { stock, x4, x8, x16, x1, m4, m8, m16, h4, h8, x6, h6, m6, end_mode };
constexpr const char* names[] = {"base","x4","x8","x16","x1","m4","m8","m16","h4","h8","x6","h6","m6"};

inline uint32_t salt = 0;
template <int T, bool Gate> struct Trial {
    static constexpr uint32_t m = Gate ? 1152 : 2560;
    static constexpr uint32_t k = Gate ? 5120 : 2304;
    static constexpr uint32_t stride = Gate ? top : 1;
    static constexpr uint32_t bytes = Format<T>::kBlockBytes;
    static constexpr uint64_t pitch = uint64_t(m) * k / 256 * bytes;
    static constexpr int normal = Gate ? 2 : 3;
    bool drops{};
    static constexpr float limit = Gate ? 10.f : 0.f;
    Buffer<uint8_t> weights{pitch * capacity + 64}, paired{Gate ? pitch * capacity + 64 : 1};
    Buffer<float> x{capacity * k}, y{capacity * m}, route{capacity};
    Buffer<int32_t> ids{capacity}, base{ints}, p2{ints}, p3{ints}, p4{ints};
    uint32_t n{}, slots{};
    const uint8_t* up = Gate ? paired.p : nullptr;
    const float* scale = Gate ? route.p : nullptr;
    Trial() {
        const uint32_t total = pitch * capacity + 64;
        fill<<<(total + 255) / 256, 256>>>(weights.p, total, bytes, 29u + T + salt);
        if (Gate) fill<<<(total + 255) / 256, 256>>>(paired.p, total, bytes, 11111u + T + salt);
        HIP_OK(hipGetLastError());
        std::vector<float> hx(capacity * k), hr(capacity);
        for (uint32_t i = 0; i < hx.size(); ++i)
            hx[i] = (int(mix(i + T + salt) % 2049) - 1024) * (1.f / 4096.f);
        for (uint32_t i = 0; i < hr.size(); ++i) hr[i] = (mix(i) % 59 + 1) / 128.f;
        x.set(hx);
        route.set(hr);
    }
    void setup(int size, int pattern) {
        n = size;
        slots = n * top;
        auto list = routes(n, pattern);
        drops = pattern == 5;
        ids.set(list);
        REQUIRE(!ds41_v41_expert_plan(ids.p, slots, base.p, nullptr));
        strix_expert::split<2><<<1, kPlanSlots>>>(ids.p, slots, p2.p, nullptr, 0);
        strix_expert::split<3><<<1, kPlanSlots>>>(ids.p, slots, p3.p, nullptr, 0);
        strix_expert::split<4><<<1, kPlanSlots>>>(ids.p, slots, p4.p, nullptr, 0);
        HIP_OK(hipGetLastError());
        if (!drops) check_groups(list, base.p, kPlanCols);
        check_groups(list, p2.p, 2);
        check_groups(list, p3.p, 3);
        check_groups(list, p4.p, 4);
    }
    template<int W, bool XReg, bool Decode = false, int C = 2, int U = normal> int custom() {
        const dim3 grid(m / (4 * W), slots);
        strix_moe::project<T, Gate, W, U, C, XReg, Decode><<<grid, W * 32>>>(
            weights.p, up, scale, base.p, slots, x.p, y.p, 1, limit);
        return hipGetLastError() == hipSuccess ? 0 : 1;
    }
    int call(int which) {
        if (which == x4) return custom<4, true>();
        if (which == x8) return custom<8, true>();
        if (which == x16) return custom<16, true>();
        if (which == x1) return custom<8, true, false, 2, 1>();
        if (which == m4) return custom<4, false>();
        if (which == m8) return custom<8, false>();
        if (which == m16) return custom<16, false>();
        if (which == h4) return custom<4, false, true>();
        if (which == h8) return custom<8, false, true>();
        if (which == x6) return custom<8, true, false, 6, 1>();
        if (which == h6) return custom<8, false, true, 6, 1>();
        if (which == m6) return custom<8, false, false, 6, 1>();
        // For the >n drops case only, give the reference groups of at most
        // two entries so that all explicitly dropped rows are initialized.
        const auto* plan = drops ? p2.p : base.p;
        const uint32_t cols = drops ? 2 : n;
        return ds41_v41_gemv_experts_grouped(T, weights.p, up, scale, limit, pitch, plan, slots,
                                             cols, x.p, k, stride, y.p, m, k, nullptr, nullptr, 1, 0);
    }
    uint64_t evaluate(int size, int pattern, int passes, int loops) {
        setup(size, pattern);
        const size_t words = m * slots;
        std::vector<uint32_t> control(words), candidate(words);
        std::array<bool, end_mode> ok{};
        int failures = 0;
        for (int j = 0; j < end_mode; ++j) {
            HIP_OK(hipMemset(y.p, 0xff, words * sizeof(float)));
            REQUIRE(call(j) == 0);
            HIP_OK(hipMemcpy(candidate.data(), y.p, words * sizeof(float), hipMemcpyDeviceToHost));
            for (size_t i = 0; i < words; ++i) {
                if ((candidate[i] & 0x7f800000u) == 0x7f800000u) {
                    std::fprintf(stderr, "nonfinite type=%d gate=%d rows=%d pattern=%d mode=%s slot=%zu word=%zu bits=%08x\n",
                        T, int(Gate), size, pattern, names[j], i / m, i % m, candidate[i]);
                    fail("non-finite output", __LINE__);
                }
            }
            if (j == stock) {
                REQUIRE(std::any_of(candidate.begin(), candidate.end(), [](auto v) { return v & 0x7fffffffu; }));
                control = candidate;
            }
            ok[j] = candidate == control;
            if (!ok[j]) {
                ++failures;
                const auto first = std::mismatch(candidate.begin(), candidate.end(), control.begin());
                std::printf("mismatch %d %d %d %d %s %zu %08x %08x\n", T, int(Gate), size, pattern,
                            names[j], size_t(first.first - candidate.begin()),*first.first,*first.second);
            }
        }
        if (pattern < 4) {
            hipEvent_t a, b;
            HIP_OK(hipEventCreate(&a));
            HIP_OK(hipEventCreate(&b));
            for (int j = 0; j < end_mode; ++j) if (ok[j]) REQUIRE(call(j) == 0);
            HIP_OK(hipDeviceSynchronize());
            for (int r = 0; r < passes; ++r) {
                std::array<float, end_mode> time{};
                for (int h = 0; h < end_mode; ++h) {
                    const int j = (r * 3 + (r % 2 ? end_mode - 1 - h : h) + T + pattern + size) % end_mode;
                    if (!ok[j]) continue;
                    HIP_OK(hipEventRecord(a, nullptr));
                    for (int i = 0; i < loops; ++i) REQUIRE(call(j) == 0);
                    HIP_OK(hipEventRecord(b, nullptr));
                    HIP_OK(hipEventSynchronize(b));
                    float elapsed = 0;
                    HIP_OK(hipEventElapsedTime(&elapsed, a, b));
                    time[j] = elapsed * 1000.f / loops;
                }
                std::printf("time %d %d %d %d %d", T, int(Gate), size, pattern, r);
                for (float v : time) std::printf(" %.3f", double(v));
                std::putchar('\n');
            }
            HIP_OK(hipEventDestroy(a));
            HIP_OK(hipEventDestroy(b));
        }
        std::fflush(stdout);
        return (uint64_t(failures) << 40) + words * (end_mode - 1);
    }
};
template<int T, bool Gate> uint64_t suite(int passes, int loops) {
    Trial<T, Gate> t;
    uint64_t score{};
    for (int tokens : {2, 4, 6, 3, 5}) {
        for (int pattern : {1, 3, 0, 2, 4, 5})
            score += t.evaluate(tokens, pattern, passes, loops);
    }
    return score;
}
} // namespace probe
int main(int argc, char** argv) {
    using namespace probe;
    const int passes = argc > 1 ? std::atoi(argv[1]) : 7;
    const int loops = argc > 2 ? std::atoi(argv[2]) : 6;
    if (argc > 3) salt = uint32_t(std::atoi(argv[3]));
    REQUIRE(passes >= 1 && passes <= 21 && loops >= 1 && loops <= 32);
    hipDeviceProp_t prop{};
    HIP_OK(hipGetDeviceProperties(&prop, 0));
    REQUIRE(!std::strncmp(prop.gcnArchName, "gfx1151", 7));
    std::printf("gfx1151 %d %d", passes, loops);
    for (auto name : names) std::printf(" %s", name);
    std::putchar('\n');
    uint64_t count{};
    count += suite<18, true>(passes, loops);
    count += suite<18, false>(passes, loops);
    count += suite<16, true>(passes, loops);
    count += suite<21, false>(passes, loops);
    count += suite<22, true>(passes, loops);
    count += suite<39, false>(passes, loops);
    count += suite<17, true>(passes, loops);
    count += suite<16, false>(passes, loops);
    HIP_OK(hipDeviceSynchronize());
    std::printf("checked %llu mismatches %llu\n",
                (unsigned long long)(count & ((1ULL << 40) - 1)), (unsigned long long)(count >> 40));
    return (count >> 40) ? 3 : 0;
}
