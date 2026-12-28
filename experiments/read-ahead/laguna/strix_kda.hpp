#pragma once
#include <cstddef>

// Host-side policy for the optional, read-only work between Gather and Wait.
namespace strix_kda {
inline constexpr std::size_t MiB = std::size_t{1} << 20;
constexpr unsigned choose_step(const char* v) noexcept {
    if (!v || !v[0] || v[1]) return 0;
    switch (v[0]) {
        case '1': return 1;
        case '2': return 2;
        case '4': return 4;
        case '8': return 8;
        default: return 0;  // original 128-bit loads
    }
}
constexpr unsigned choose_groups(const char* v) noexcept {
    if (!v || !v[0] || v[1] != '0' || v[2]) return 160;
    switch (v[0]) {
        case '1': return 10;
        case '2': return 20;
        case '4': return 40;
        case '8': return 80;
        default: return 160;
    }
}
// Zero removes just the optional reads. It cannot remove or reorder a collective.
constexpr int mib(const char* v) noexcept {
    return v && v[0] >= '0' && v[0] <= '8' && !v[1] ? v[0] - '0' : -1;
}
constexpr std::size_t limit(int configured, std::size_t fallback, std::size_t slab) noexcept {
    const std::size_t cap = configured < 0 || configured > 8 ? fallback : std::size_t(configured) * MiB;
    return cap < slab ? cap : slab;
}
#if defined(__HIPCC__)
__host__ __device__
#endif
constexpr unsigned samples(unsigned vectors, unsigned step) noexcept {
    return !step ? 0u : (vectors / step) + unsigned(vectors % step != 0);
}
} // namespace strix_kda
