#pragma once
#include <cstddef>

namespace strix_hint {

// One sample touches the first 32 bits of every Step-th 16-byte vector.
// 0 keeps the original vector loop. This does not select model weights.
constexpr unsigned step(const char* v) noexcept {
    if (!v || !v[0] || v[1]) return 0;
    switch (v[0]) {
        case '1': return 1;
        case '2': return 2;
        case '4': return 4;
        case '8': return 8;
        default: return 0;
    }
}
constexpr unsigned groups(const char* v) noexcept {
    if (!v || !v[0] || v[1] != '0' || v[2]) return 40;
    switch (v[0]) {
        case '1': return 10;
        case '2': return 20;
        case '8': return 80;
        default: return 40;
    }
}
constexpr std::size_t budget(const char* v, std::size_t fallback) noexcept {
    if (!v || v[0] < '1' || v[0] > '8' || v[1]) return fallback;
    return std::size_t(v[0] - '0') << 20;
}
#if defined(__HIPCC__)
__host__ __device__
#endif
constexpr unsigned samples(unsigned vectors, unsigned step_size) noexcept {
    return step_size == 0 ? 0 : vectors / step_size + unsigned(vectors % step_size != 0);
}
} // namespace strix_hint
