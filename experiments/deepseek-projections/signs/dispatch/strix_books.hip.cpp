// SPDX-License-Identifier: MIT
// No data allocations, stream changes or changes to the bridge byte count.
#include "formats.hpp"
#include "strix_books.hpp"
#include "signs/strix_access.hpp"
#include "grid/strix_lut.hpp"
namespace strix_books {
template<Path P,bool Gate,int C>
static int launch(const View& a) {
    constexpr int mode=int(P)-int(Path::bytes);
    const auto* w=static_cast<const uint8_t*>(a.w);
    const dim3 blocks(a.m/(4*kWaves),a.slots);
    if constexpr(P==Path::parity) {
        static_assert(!Gate);
        strix_signs::lane<1,16,9,false,C,false><<<blocks,kWave*kWaves>>>(
            w,nullptr,nullptr,nullptr,nullptr,0.f,a.x,a.y,a.m,a.k,
            a.plan,a.pitch,a.step,a.per,1,1);
    } else {
        static_assert(mode>=0 && mode<=4);
        strix_iq3::lane<mode,18,2,Gate,C,false,(mode==4)><<<blocks,kWave*kWaves>>>(
            w,static_cast<const uint8_t*>(a.up),nullptr,nullptr,a.scale,Gate?10.f:0.f,
            a.x,a.y,a.m,a.k,a.plan,a.pitch,a.step,a.per,1,1);
    }
    if(hipGetLastError()!=hipSuccess) return 1;
    ds41_v41_bridge(a.slots*a.pitch*(Gate?2u:1u));
    return 0;
}
template<Path P,bool Gate> static int submit(const View& a) {
    if(a.n<=2)return launch<P,Gate,2>(a);
    if(a.n<=4)return launch<P,Gate,4>(a);
    return launch<P,Gate,6>(a);
}
template<Path P> static int send(const View& a) {
    return a.up?submit<P,true>(a):submit<P,false>(a);
}
int run(const View& a,Path p) {
    switch(p) {
        case Path::parity: return !a.up?submit<Path::parity,false>(a):1;
        case Path::bytes: return send<Path::bytes>(a);
        case Path::half: return send<Path::half>(a);
        case Path::compact: return send<Path::compact>(a);
        case Path::wide: return send<Path::wide>(a);
        case Path::reuse: return send<Path::reuse>(a);
        default: return 1;
    }
}
} // namespace strix_books
