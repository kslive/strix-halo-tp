// SPDX-License-Identifier: MIT
// Both GPUs exchange the same number of bytes, even for an odd prompt.
// A single shared boundary row stays on rank 0. No padding enters the model.
#pragma once
#include <cstdint>
namespace strix_interval {
inline constexpr int threshold = 64;
inline constexpr int stripe = 256;
inline constexpr int limit = 4096;
static_assert(threshold>=64 && threshold<=512);
constexpr bool irregular(int rows) {
    return rows >= threshold && rows <= limit && rows % (stripe*2) != 0;
}
constexpr std::uint32_t policy(bool enabled, bool check) {
    // Older ranks have no bits above the low mode options in the hello.
    return enabled ? (std::uint32_t(threshold) << 16) | (check ? 0x80000000u : 0u) : 0u;
}
struct Interval {
    int total, count;
    constexpr int start(int rank) const { return rank ? total-count : 0; }
    constexpr int amount(int offset) const { return count-offset < stripe ? count-offset : stripe; }
    constexpr int omit(int rank,int offset) const { return rank && !offset ? count*2-total : 0; }
};
constexpr Interval plan(int rows) {
    return rows >= threshold && rows <= limit ? Interval{rows,(rows+1)/2} : Interval{};
}
} // namespace strix_interval
