// SPDX-License-Identifier: MIT
// Seven stored sign bits. The eighth makes the Hamming weight even.
#pragma once
#include <cstdint>
#if defined(__HIPCC__)
#define STRIX_INLINE __device__ __host__ __forceinline__
#else
#define STRIX_INLINE inline
#endif
namespace strix_signs {
STRIX_INLINE constexpr uint8_t expand(uint32_t x) {
    return static_cast<uint8_t>(x | ((__builtin_popcount(x) & 1u) << 7));
}
} // namespace strix_signs
#undef STRIX_INLINE
