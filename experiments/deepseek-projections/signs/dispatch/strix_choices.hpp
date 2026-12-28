// SPDX-License-Identifier: MIT
#pragma once
#include <array>
namespace strix_books {
// Index by verification width minus two. Zero keeps the original lane kernel.
inline constexpr std::array<unsigned,5> down_mode{0,0,0,0,0};
inline constexpr std::array<unsigned,5> gate_mode{2,0,0,0,0};
} // namespace strix_books
