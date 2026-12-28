// SPDX-License-Identifier: MIT
// Dispatch only for the shape, layout and slot rules exercised by both ranks.
#pragma once
#include <cstdint>
#include "strix_choices.hpp"
namespace strix_books {
enum class Path : unsigned { stock, parity, bytes, half, compact, wide, reuse };
struct View {
    const void* w;
    const void* up;
    const float* scale;
    const int32_t* plan;
    const float* x;
    float* y;
    uint64_t pitch;
    uint32_t m,k,n,slots,step,per;
    int type,zero_dropped,unordered;
    bool indirect;
};
constexpr unsigned parse(const char* x) {
    return x && *x && !x[1] && *x>='1' && *x<='3' ? unsigned(*x-'0') : 0u;
}
inline Path select(const View& v,unsigned policy) {
    if(!policy || policy>3 || !v.w || !v.plan || !v.x || !v.y || v.indirect ||
       v.zero_dropped!=1 || v.unordered || v.n<2 || v.n>6 || v.slots!=6*v.n ||
       v.step!=v.k || (reinterpret_cast<uintptr_t>(v.x)&15u)) return Path::stock;
    const bool gate=v.up!=nullptr;
    if(gate) {
        if(!v.scale || v.m!=1152 || v.k!=5120 || v.per!=6) return Path::stock;
    } else if(v.scale || v.m!=2560 || v.k!=2304 || v.per!=1) return Path::stock;
    const auto blocks=uint64_t(v.m)*v.k/256;
    if((policy&1u) && !gate && v.type==16 && v.pitch==blocks*66)
        return Path::parity;
    if((policy&2u) && v.type==18 && v.pitch==blocks*98) {
        const auto mode=gate?gate_mode[v.n-2]:down_mode[v.n-2];
        if(mode>=2 && mode<=6)return static_cast<Path>(mode);
    }
    return Path::stock;
}
// The caller must not retry a submitted launch if it returns an error.
int run(const View&,Path);
} // namespace strix_books
