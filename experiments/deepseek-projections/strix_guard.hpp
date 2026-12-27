// SPDX-License-Identifier: MIT
// Strictly the resident TP2, ordered-stream, six-expert path.
#pragma once
#include <cstdint>
namespace strix_moe {
struct Input {
    const void* w;
    const void* up;
    const float* scale;
    const int32_t* plan;
    const float* x;
    float* y;
    uint32_t m,k,n,slots,step,per;
    float clamp;
    int type;
};
enum Path : int { stock, x4, m4, x6, h6, m6 };
inline Path select(const Input& t,unsigned policy) {
    if ((policy!=1 && policy!=2) || !t.w || !t.plan || !t.x || !t.y ||
        t.step!=t.k || t.n<2 || t.n>6 || t.slots!=6*t.n ||
        (reinterpret_cast<uintptr_t>(t.x)&15u)) return stock;
    const bool mixed=policy==2;
    if (t.up) {
        if (t.m!=1152 || t.k!=5120 || t.per!=6 || !t.scale || t.clamp!=10.f)
            return stock;
        if(t.type==16 && t.n==2)return m4;
        if(t.type==22 && t.n>=3)
            return t.n==(mixed?5u:4u)?m6:x6;
        if(mixed && t.n==2) {
            if(t.type==18)return x4;
            if(t.type==17)return m4;
        }
    } else {
        if(t.m!=2560 || t.k!=2304 || t.per!=1 || t.scale || t.clamp!=0.f)
            return stock;
        if(t.type==18 && (t.n==2 || (mixed && t.n>4)))return h6;
        if(t.type==16 && t.n==2)return m4;
        if(mixed && t.type==16)return h6;
        if(mixed && t.type==39)return m6;
    }
    return stock;
}
int run(const Input& in, Path path);
} // namespace strix_moe
