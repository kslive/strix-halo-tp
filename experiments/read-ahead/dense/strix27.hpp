#pragma once
#include <cstddef>
#include <cstdint>

namespace strix27 {
// A row in the intermediate FP32 sum has 5,120 values. The hint is a
// separate read-only range validated by the model's PRIME27 setup.
constexpr bool row_shape(std::size_t sum_bytes, std::size_t weight_bytes,
                         unsigned readers) noexcept {
    constexpr std::size_t row = 5120 * sizeof(float);
    return (readers == 20 || readers == 40 || readers == 80) &&
           sum_bytes >= row && sum_bytes <= 8 * row && sum_bytes % row == 0 &&
           weight_bytes >= 16 && weight_bytes <= (8u << 20) && weight_bytes % 16 == 0;
}
inline unsigned setting(const char* env) noexcept {
    if (!env || env[0] == 0 || env[1] != '0' || env[2] != 0) return 0;
    return env[0] == '2' ? 20 : env[0] == '4' ? 40 : env[0] == '8' ? 80 : 0;
}
}  // namespace strix27
