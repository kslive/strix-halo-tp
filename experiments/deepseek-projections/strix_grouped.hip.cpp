// SPDX-License-Identifier: MIT
// The format and lookup tables come from the pinned Gufo checkout.
#include "formats.hpp"
#include "strix_guard.hpp"
#include "strix_moe.hpp"
namespace strix_moe {
template<int T, bool Gate, int W, int U, int C, bool XReg, bool Decode=false>
static int launch(const Input& v) {
    const dim3 grid(v.m/(4*W),v.slots);
    project<T,Gate,W,U,C,XReg,Decode><<<grid,W*32>>>(
        static_cast<const uint8_t*>(v.w),static_cast<const uint8_t*>(v.up),
        v.scale,v.plan,v.slots,v.x,v.y,1,v.clamp);
    return hipGetLastError()==hipSuccess?0:1;
}
int run(const Input& v,Path path) {
    if (path==stock || (select(v,1)!=path && select(v,2)!=path)) return -1;
    if(v.up) {
        if(v.type==16 && path==m4)return launch<16,true,4,2,2,false>(v);
        if(v.type==17 && path==m4)return launch<17,true,4,2,2,false>(v);
        if(v.type==18 && path==x4)return launch<18,true,4,2,2,true>(v);
        if(v.type==22 && path==x6)return launch<22,true,8,1,6,true>(v);
        if(v.type==22 && path==m6)return launch<22,true,8,1,6,false>(v);
    } else {
        if(v.type==18 && path==h6)return launch<18,false,8,1,6,false,true>(v);
        if(v.type==16 && path==m4)return launch<16,false,4,3,2,false>(v);
        if(v.type==16 && path==h6)return launch<16,false,8,1,6,false,true>(v);
        if(v.type==39 && path==m6)return launch<39,false,8,1,6,false>(v);
    }
    return -1;
}
} // namespace strix_moe
