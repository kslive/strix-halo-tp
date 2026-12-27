// SPDX-License-Identifier: MIT
// gfx1151 dense Q8_0 row projections, greedy TP2 shapes only.
// Use the Gufo Q8_0 arithmetic. Keep each 32-value dot, task reduction,
// and slice addition in the original order.
#pragma once
#include "ds41_gemv_formats.hpp"
namespace strix_q8 {
static constexpr unsigned chunk_bytes = 34;
using u32 = uint32_t;
using u8 = uint8_t;
using u16 = uint16_t;

// Optional in-memory test layout. Each 32-value block stores two aligned
// vectors and the original half scale. The input mapping stays read-only.
template<int Layout>
__host__ __device__ __forceinline__ u32 pos(u32 row, u32 block, u32 t, u32 blocks) {
    if constexpr (Layout == 2) return ((row / 4 * blocks + block) * 4 + row % 4) * 8 + t;
    if constexpr (Layout == 3) return ((row / 32 * blocks + block) * 8 + t) * 32 + row % 32;
    return (row * blocks + block) * 8 + t;
}
template<int Layout>
__global__ void reorder(const u8* __restrict__ in, u8* __restrict__ out, u32 chunks, u32 blocks) {
    const u32 i = blockIdx.x * blockDim.x + threadIdx.x;
    if (i >= chunks) return;
    const u32 p = pos<Layout>(i / (8 * blocks), (i >> 3) % blocks, i & 7, blocks);
    const auto* src = in + i * chunk_bytes;
    auto* v = reinterpret_cast<uint4*>(out);
    uint4 lo, hi;
    __builtin_memcpy(&lo, src + 2, 16);
    __builtin_memcpy(&hi, src + 18, 16);
    v[p] = lo;
    v[chunks + p] = hi;
    reinterpret_cast<u16*>(out + 32 * chunks)[p] = *reinterpret_cast<const u16*>(src);
}
struct Pair {uint4 lo, hi; u32 scale;};
template<int Layout>
__device__ __forceinline__ auto load(const u8* src, u32 i, u32 chunks, int t) {
    if constexpr (Layout == 0) {
        return Format<8>::LoadSplit(src + (i & ~7u) * chunk_bytes, t);
    } else {
        const auto* ptr = reinterpret_cast<const uint4*>(src);
        const auto* sc = reinterpret_cast<const u16*>(src + 32 * chunks);
        return Pair{ptr[i], ptr[chunks+i], sc[i]};
    }
}
template<int Layout, class Raw>
__device__ __forceinline__ void unpack(const Raw& data, int t, float (&values)[32]) {
    if constexpr (Layout == 0) {
        Format<8>::DecodeSplit(data, t, values);
    } else {
        const float d = ds41_gemv_tasks::HalfBits(data.scale);
        const auto* a = reinterpret_cast<const int8_t*>(&data.lo);
        const auto* b = reinterpret_cast<const int8_t*>(&data.hi);
#pragma unroll
        for (u32 j=0; j<16; ++j) {
            values[j] = d * float(a[j]);
            values[16+j] = d * float(b[j]);
        }
    }
}

template<int N, int S, int Layout, bool Linear, int U=1, int Threads=256>
__global__ void __launch_bounds__(Threads) product(
        const u8* __restrict__ src, const float* __restrict__ x, float* __restrict__ y,
        u32 m, u32 k, u32 group, u32 xs, u32 ys) {
    static_assert(N>=1 && N<=6 && (S==4 || S==8) && Threads % (S*8)==0);
    constexpr int Rows = Threads/(S*8);
    __shared__ float part[N][Rows][S];
    const u32 tid = threadIdx.x;
    const int t = int(tid % 8);
    const u32 lr = Linear ? tid / (8*S) : (tid / 8) % Rows;
    const u32 slice = Linear ? (tid / 8) % S : tid / (8*Rows);
    const u32 row = blockIdx.x * Rows + lr;
    const u32 blocks = k / 256, chunks = m * (k/32);
    const auto* xp = x + (row / group) * k;
    float acc[N]{};
    using Raw = decltype(load<Layout>(src,0,0,t));
    for (u32 base=slice; base<blocks; base+=S*U) {
        Raw raw[U];
#pragma unroll
        for (int u=0; u<U; ++u) {
            const u32 b=base+u*S;
            if (u==0 || b<blocks) raw[u]=load<Layout>(src,pos<Layout>(row,b,t,blocks),chunks,t);
        }
#pragma unroll
        for (int u=0; u<U; ++u) {
            const u32 b=base+u*S;
            if (u && b>=blocks) break;
            float w[32];
            unpack<Layout>(raw[u],t,w);
#pragma unroll
            for(int c=0;c<N;++c) acc[c]=Format<8>::Dot(acc[c],w,t,xp+c*xs+b*256);
        }
    }
#pragma unroll
    for(int c=0;c<N;++c) {
#pragma unroll
        for(int d=4;d;d>>=1) acc[c]+=__shfl_xor(acc[c],d,32);
        if(t==0) part[c][lr][slice]=acc[c];
    }
    __syncthreads();
    if(tid < Rows*N) {
#pragma clang fp reassociate(off)
        const int c=tid/Rows, r=tid%Rows;
        float v=part[c][r][0];
#pragma unroll
        for(int j=1;j<S;++j) v+=part[c][r][j];
        y[c*ys+blockIdx.x*Rows+r]=v;
    }
}
struct Projection {
    const u8* src;
    const float* x;
    float* y;
    u32 m, k, group, xs, ys;
    template<int N,int S,int Layout,bool Linear,int U=1,int Threads=256>
    void launch() const {
        constexpr int Rows=Threads/(8*S);
        product<N,S,Layout,Linear,U,Threads><<<m/Rows,Threads>>>(src,x,y,m,k,group,xs,ys);
    }
};
} // namespace strix_q8
