// SPDX-License-Identifier: MIT
// Read-only hints for small TP2 decode batches. Sizes are limits per exchange.
#pragma once
#include <cstddef>
#include <cstdint>
namespace strix_overlap {
enum Site : unsigned { output=1, shared=2, routed=4, next=8 };
struct Policy {
    unsigned mask{}, step{};
    bool until_ready{}, experts{};
};
constexpr Policy decode(const char* x) noexcept {
    if (!x || !*x || x[1]) return {};
    switch (*x) {
    case '1': return {15,64,true,true};
    case '2': return {5,64,true,true};
    case '3': return {4,64,true,true};
    case '4': return {1,64,true,false};
    case '5': return {5,64,false,true};
    case '6': return {13,64,true,true};
    case '7': return {10,64,true,false};
    case '8': return {5,128,true,true};
    case '9': return {5,64,true,false};
    default: return {};
    }
}
constexpr std::size_t budget(Policy p, Site site, std::size_t n,
                             bool resident, bool greedy) {
    if (!(p.mask&site) || !resident || !greedy || !n || n>6 ||
        !(p.step==64 || p.step==128)) return 0;
    // The combined FFN exchange has six routed slots per position.
    // The two narrower gather sites have a much shorter wait.
    constexpr unsigned kib[]{0,3072,4608,6144,7680,9216,10240};
    return (site==output||site==routed?kib[n]:1024u)*std::size_t(1024);
}
struct Span {
    const std::uint8_t* p{};
    std::uint32_t bytes{};
};
struct Read {
    Span a,b;
    const std::uint8_t* experts{};
    const std::int32_t* ids{};
    std::uint32_t count{}, stride{}, slots{}, tail{};
    std::uint32_t total() const { return a.bytes+b.bytes+tail; }
};
constexpr std::size_t bound(std::size_t bytes, std::size_t limit, std::uintptr_t addr) {
    if (!addr || (addr&3) || bytes>UINTPTR_MAX-addr) return 0;
    return (bytes<limit?bytes:limit)&~std::size_t(127);
}
inline Span prefix(const void* ptr,std::size_t bytes,std::size_t limit) {
    if (limit>10u*1024*1024) return {};
    const auto n=bound(bytes,limit,reinterpret_cast<std::uintptr_t>(ptr));
    return {static_cast<const std::uint8_t*>(ptr),static_cast<std::uint32_t>(n)};
}
inline void extend(Read& r, const void* weights, std::size_t length,
                   const std::int32_t* ids, std::uint32_t count, std::uint32_t slots,
                   std::size_t limit) {
    if (r.tail || !count || count>1024 || !ids || !slots || slots>36 || slots%6 ||
        !weights || length%count || !length || (reinterpret_cast<std::uintptr_t>(ids)&3) ||
        limit>10u*1024*1024 || r.total()>=limit) return;
    if (bound(length,length,reinterpret_cast<std::uintptr_t>(weights))!=length) return;
    const auto pitch=length/count;
    if (pitch>UINT32_MAX || pitch%128) return;
    const auto range=pitch*slots, free=limit-r.total();
    const auto tail=(free<range?free:range)&~std::size_t(127);
    if (!tail) return;
    r.experts=static_cast<const std::uint8_t*>(weights);
    r.ids=ids;
    r.count=count;
    r.stride=static_cast<std::uint32_t>(pitch);
    r.slots=slots;
    r.tail=static_cast<std::uint32_t>(tail);
}
#if defined(__HIPCC__)
#define ST_READ_HD __host__ __device__ __forceinline__
#else
#define ST_READ_HD inline
#endif
// No assumption about route order. A dropped or invalid slot is never read.
ST_READ_HD const std::uint8_t* lookup(const Read& r,std::uint32_t i) {
    if (i&3u) return nullptr;
    if (i<r.a.bytes) return r.a.p+i;
    i-=r.a.bytes;
    if (i<r.b.bytes) return r.b.p+i;
    i-=r.b.bytes;
    if (i>=r.tail || !r.stride) return nullptr;
    const auto slot=i/r.stride;
    if (slot>=r.slots) return nullptr;
    const auto expert=static_cast<std::uint32_t>(r.ids[slot]);
    if (expert>=r.count) return nullptr;
    return r.experts+std::size_t(expert)*r.stride+(i%r.stride);
}
#undef ST_READ_HD
} // namespace strix_overlap
