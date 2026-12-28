// SPDX-License-Identifier: MIT
// Optional prefetch during the combined shared/routed FP32 exchange.
#pragma once
#include "strix_ahead.hpp"
#include <cstddef>
#include <cstdint>

namespace strix_mid {
struct Policy { unsigned mib{}, blocks{}; };
constexpr Policy decode(const char* x) noexcept {
    if (!x || !*x || x[1]) return {};
    switch (*x) {
    case '1': return {2,80};
    case '2': return {4,80};
    case '3': return {8,80};
    case '4': return {8,40};
    case '5': return {8,160};
    default: return {};
    }
}
constexpr std::size_t prefix(Policy p, std::size_t n, bool resident,
                             bool argmax, std::size_t size, std::uintptr_t base) {
    if (!resident || !argmax || n<1 || n>6 ||
        !(p.mib==8 || ((p.mib==2 || p.mib==4) && p.blocks==80)) ||
        !(p.blocks==40 || p.blocks==80 || p.blocks==160)) return 0;
    return strix_ahead::bound(size, std::size_t(p.mib)*1024*1024, base);
}
// Restrict the hint to equal-size FP32 halves at the combined join.
// Validate offsets before subtracting and dimensions before multiplying.
constexpr std::size_t end(std::size_t last, std::size_t capacity,
                          std::size_t offset, std::size_t rows,
                          std::size_t left, std::size_t right,
                          std::size_t bytes) {
    if (!rows || rows>36 || !left || left>4096 || left!=right ||
        bytes!=sizeof(float) || offset<last || offset>capacity ||
        (offset&15)) return 0;
    const auto length=(rows*left*bytes+15)&~std::size_t(15);
    return length<=capacity-offset ? offset+length : 0;
}
} // namespace strix_mid
