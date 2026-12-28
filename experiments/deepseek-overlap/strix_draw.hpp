// SPDX-License-Identifier: MIT
// Both ranks see the same full logits after the TP vocabulary gather.
// The existing per-row sampler requires the exact same draw on both.
#pragma once
#include <bit>
#include <cstdint>
#include <cstdlib>
namespace strix_draw {
constexpr unsigned parse(const char* x) noexcept {
    return x && *x && !x[1] && (*x=='1'||*x=='2')?unsigned(*x-'0'):0u;
}
inline unsigned mode() {
    static const unsigned n=parse(std::getenv("STRIX_DSPARK_DRAW"));
    return n;
}
// Do not serialize a session, request, token or pointer. No padding.
struct Proposal {
    std::uint64_t state{}, position{};
    std::uint32_t tag{}, temperature{}, room{}, flags{};
};
static_assert(sizeof(Proposal)==32);
constexpr Proposal make(unsigned policy,unsigned rank,float temperature,
                        std::uint64_t state,std::uint64_t pos,std::uint32_t room,
                        bool ready,bool constrained) noexcept {
    return {state,pos,0x53540200u+policy,std::bit_cast<std::uint32_t>(temperature),room,
            rank | (ready?2u:0u) | (constrained?4u:0u)};
}
constexpr bool compatible(Proposal a,Proposal b) noexcept {
    return (a.tag==0x53540201u || a.tag==0x53540202u) && a.tag==b.tag &&
           a.position==b.position && a.room==b.room && a.state==b.state &&
           a.temperature>=0x00800000u && a.temperature<0x7f800000u &&
           a.temperature==b.temperature &&
           ((a.flags==2&&b.flags==3)||(a.flags==3&&b.flags==2));
}
} // namespace strix_draw
