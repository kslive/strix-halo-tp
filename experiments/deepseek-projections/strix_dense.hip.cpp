// SPDX-License-Identifier: MIT
#include "ds41_v41.h"
#include "strix_q8.hpp"
#include "strix_schedule.hpp"

namespace strix_dense {
int encode(int j, const Slot& slot) {
    if (j<0 || j>=3 || !slot.original || !slot.packed ||
        (reinterpret_cast<uintptr_t>(slot.packed)&15u)) return 1;
    const auto chunks=uint32_t(spec[j].bytes()/34);
    const auto blocks=spec[j].cols/256;
    const auto* src=static_cast<const uint8_t*>(slot.original);
    auto* out=static_cast<uint8_t*>(slot.packed);
    if (slot.layout==1)
        strix_q8::reorder<1><<<(chunks+255)/256,256>>>(src,out,chunks,blocks);
    else if (slot.layout==2)
        strix_q8::reorder<2><<<(chunks+255)/256,256>>>(src,out,chunks,blocks);
    else return 1;
    return hipGetLastError()==hipSuccess ? 0 : 1;
}
template<int J, int N, int Mode> int launch(const Slot& slot, const float* x, float* y) {
    if constexpr (!Mode) return -1;
    constexpr Shape s=spec[J];
    constexpr int S=s.slices;
    constexpr bool packed=Mode==3 || Mode==4 || Mode==6 || Mode==7 || Mode==9 || Mode==10;
    constexpr bool linear=Mode==2 || Mode==3 || Mode==6 || Mode==9;
    constexpr int layout=packed ? (linear ? 1 : 2) : 0;
    constexpr int unroll=(Mode==5 || Mode==6 || Mode==7)?2:1;
    constexpr int threads=Mode>=8?128:256;
    const auto* src=static_cast<const uint8_t*>(packed?slot.packed:slot.original);
    if (!src || (packed && slot.layout!=layout)) return -1;
    strix_q8::Projection p{src,x,y,s.rows,s.cols,s.group,s.x_stride,s.rows};
    p.launch<N,S,layout,linear,unroll,threads>();
    if (hipGetLastError()!=hipSuccess) return 1;
    ds41_v41_bridge(s.bytes());
    return 0;
}
template<int J, int N> int run(const Slot& slot, const float* x, float* y) {
    if (slot.packed) return launch<J,N,both[J][N-1]>(slot,x,y);
    return launch<J,N,plain[J][N-1]>(slot,x,y);
}
template<int J> int rows(int n,const Slot& slot, const float* x,float* y) {
    switch (n) {
        case 1:return run<J,1>(slot,x,y);
        case 2:return run<J,2>(slot,x,y);
        case 3:return run<J,3>(slot,x,y);
        case 4:return run<J,4>(slot,x,y);
        case 5:return run<J,5>(slot,x,y);
        case 6:return run<J,6>(slot,x,y);
        default:return -1;
    }
}
int execute(int j, int n,const Slot& slot,const float* x,float* y) {
    switch(j) {
        case 0:return rows<0>(n,slot,x,y);
        case 1:return rows<1>(n,slot,x,y);
        case 2:return rows<2>(n,slot,x,y);
        default:return -1;
    }
}
} // namespace strix_dense
