// SPDX-License-Identifier: MIT
// TP=2 Q6_K. One 256-element block uses 3 planes of quadwords,
// 8 pairs of signed scales, and one FP16 multiplier. No extra padding.
#pragma once
#include "ds41_gemv_formats.hpp"
namespace strix_q6 {
using u32=uint32_t;
using u8=uint8_t;
using u16=uint16_t;
using Q=Format<14>;
static_assert(Q::kBlockBytes==210 && Q::kTasks==8);
template<int Layout>
__host__ __device__ __forceinline__ u32 pos(u32 row, u32 b, u32 blocks) {
    if constexpr (Layout == 2) return (row/4*blocks+b)*4+row%4;
    return row*blocks+b;
}
template<int Layout>
__global__ void reorder(const u8* __restrict__ in, u8* __restrict__ out, u32 chunks, u32 blocks) {
    const u32 i=blockDim.x*blockIdx.x+threadIdx.x;
    if(i>=chunks)return;
    const auto* src=in+i*210;
    const u32 block=pos<Layout>(i/blocks,i%blocks,blocks);
    auto* v=reinterpret_cast<uint4*>(out);
#pragma unroll
    for(int p=0;p<4;++p) {
        const int n=p/2,h=p%2;
        uint4 a,b,c;
        __builtin_memcpy(&a,src+64*n+16*h,16);
        __builtin_memcpy(&b,src+64*n+16*h+32,16);
        __builtin_memcpy(&c,src+128+32*n+16*h,16);
        v[4*block+p]=a;
        v[4*chunks+4*block+p]=b;
        v[8*chunks+4*block+p]=c;
#pragma unroll
        for(int r=0;r<2;++r) {
            const int t=2*p+r;
            const auto* scale=src+192+8*n+h+4*r;
            auto* pair=out+192*chunks+16*block+2*t;
            pair[0]=scale[0]; pair[1]=scale[2];
        }
    }
    reinterpret_cast<u16*>(out+208*chunks)[block]=*reinterpret_cast<const u16*>(src+208);
}
template<int Layout>
__device__ __forceinline__ Q::SplitRaw load(const u8* src,u32 block,u32 chunks,int t){
    if constexpr(Layout==0) return Q::LoadSplit(src+block*210,t);
    Q::SplitRaw raw;
    const u32 p=block*4+t/2;
    const auto* v=reinterpret_cast<const uint4*>(src);
    const auto* scale=reinterpret_cast<const int8_t*>(src+192*chunks+16*block+2*t);
    raw.a=v[p]; raw.b=v[4*chunks+p]; raw.h=v[8*chunks+p];
    raw.s0=scale[0]; raw.s1=scale[1];
    raw.d=ds41_gemv_tasks::HalfBits(reinterpret_cast<const u16*>(src+208*chunks)[block]);
    return raw;
}
template<int N, int S, int Layout, bool Linear, int U=1, int Threads=256>
__global__ void __launch_bounds__(Threads) product(
        const u8* __restrict__ src, const float* __restrict__ x, float* __restrict__ y,
        u32 m, u32 k, u32 group, u32 xs, u32 ys) {
    static_assert(N>=1 && N<=6 && (S==2 || S==8) && Threads % (S*8)==0);
    constexpr int Rows = Threads/(S*8);
    __shared__ float part[N][Rows][S];
    const u32 tid = threadIdx.x;
    const int t = int(tid % 8);
    const u32 lr = Linear ? tid / (8*S) : (tid / 8) % Rows;
    const u32 slice = Linear ? (tid / 8) % S : tid / (8*Rows);
    const u32 row = blockIdx.x * Rows + lr;
    const u32 blocks = k / 256, chunks = m * blocks;
    const auto* xp = x + (row / group) * k;
    float acc[N]{};
    using Raw = decltype(load<Layout>(src,0,0,t));
    for (u32 base=slice; base<blocks; base+=S*U) {
        Raw raw[U];
#pragma unroll
        for (int u=0; u<U; ++u) {
            const u32 b=base+u*S;
            if (u==0 || b<blocks) raw[u]=load<Layout>(src,pos<Layout>(row,b,blocks),chunks,t);
        }
#pragma unroll
        for (int u=0; u<U; ++u) {
            const u32 b=base+u*S;
            if (u && b>=blocks) break;
            float w[32];
            Format<14>::DecodeSplit(raw[u],t,w);
#pragma unroll
            for(int c=0;c<N;++c) acc[c]=Format<14>::Dot(acc[c],w,t,xp+c*xs+b*256);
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
} // namespace strix_q6
