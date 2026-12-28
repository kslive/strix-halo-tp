// SPDX-License-Identifier: MIT
#pragma once
#include <cstddef>

namespace strix_payload {
inline constexpr std::size_t MiB = 1u << 20;
constexpr unsigned profile(const char* v) noexcept {
    return v && v[0] >= '1' && v[0] <= '4' && !v[1] ? unsigned(v[0]-'0') : 0u;
}
// A little fixed work plus a term for the number of bytes in the peer partial.
// Values are experimental. The maximum and each tensor's byte bounds still apply.
constexpr std::size_t limit(unsigned mode,std::size_t payload,bool after,std::size_t cap) noexcept {
    if (!mode || mode>4 || !payload || payload>131072 || (payload&15u)) return cap;
    const auto offset = mode==3 ? 3*MiB : (mode==2 || (mode==4 && after)) ? 2*MiB : MiB;
    const auto slope = mode==1 ? 96u : (mode==2 || (mode==4 && after)) ? 128u : 64u;
    const auto bytes = offset + slope*payload;
    return bytes < cap ? bytes : cap;
}
} // namespace strix_payload
