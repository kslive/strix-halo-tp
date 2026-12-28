// SPDX-License-Identifier: MIT
// Explore larger read windows during TP2 communication.
// This header is also exercised without a GPU.
#pragma once
#include <cstddef>
#include <cstdint>
namespace strix_ahead {
enum Site : unsigned { output=1, shared=2, next=4 };
struct Policy {
    unsigned mask{}, limit_kib{}, blocks{};
};
constexpr Policy decode(const char* x) noexcept {
    if (!x || !*x || x[1]) return {};
    switch (*x) {
    case '1': return {7,8192,80};
    case '2': return {7,10240,80};
    case '3': return {7,12288,80};
    case '4': return {7,16384,80};
    case '5': return {7,20480,80};
    case '6': return {7,8192,40};
    case '7': return {7,8192,160};
    case '8': return {7,12288,40};
    case '9': return {7,12288,160};
    default: return {};
    }
}
constexpr std::size_t budget(Policy p, Site site, std::size_t rows, bool single,
                             bool resident, bool greedy) {
    if (!single || !resident || !greedy || !rows || rows>6 ||
        !(p.mask&site) || !p.blocks || p.blocks>160 || p.limit_kib>20480) return 0;
    return std::size_t(p.limit_kib)*1024;
}
constexpr std::size_t bound(std::size_t bytes, std::size_t allowed, std::uintptr_t addr) {
    if (!addr || (addr&15) || bytes>UINTPTR_MAX-addr) return 0;
    return (allowed<bytes?allowed:bytes)&~std::size_t(15);
}
} // namespace strix_ahead
