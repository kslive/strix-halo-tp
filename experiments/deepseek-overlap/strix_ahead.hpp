// SPDX-License-Identifier: MIT
// Size a bounded read of resident weights during TP2 communication.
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
    case '1': return {7,2048,80};
    case '2': return {7,4096,80};
    case '3': return {7,6144,80};
    case '4': return {7,8192,80};
    case '5': return {1,4096,80};
    case '6': return {2,4096,80};
    case '7': return {4,4096,80};
    case '8': return {7,4096,32};
    case '9': return {7,4096,160};
    default: return {};
    }
}
constexpr std::size_t budget(Policy p, Site site, std::size_t rows, bool single,
                             bool resident, bool greedy) {
    if (!single || !resident || !greedy || !rows || rows>6 ||
        !(p.mask&site) || !p.blocks || p.blocks>160 || p.limit_kib>8192) return 0;
    return std::size_t(p.limit_kib)*1024;
}
constexpr std::size_t bound(std::size_t bytes, std::size_t allowed, std::uintptr_t addr) {
    if (!addr || (addr&15) || bytes>UINTPTR_MAX-addr) return 0;
    return (allowed<bytes?allowed:bytes)&~std::size_t(15);
}
} // namespace strix_ahead
