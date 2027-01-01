// SPDX-License-Identifier: MIT
#pragma once
#include "../repeated-edits/measurements.hpp"
namespace st::edit_cursor {
using repeated_edits::StudyProfile;
inline constexpr std::array<StudyProfile,3> series{{
    {"a3b", "qwen4-gufo-pair", "Qwen4 35B A3B", "qwen", 4681, 7679},
    {"flash-q2", "qwen-fast-pair", "Qwen3.8 Flash Next Q2", "qwen", 3943, 8669},
    {"flash-q4", "qwen-quality-pair", "Qwen3.8 Flash Next Q4", "qwen", 3943, 8669},
}};
} // namespace st::edit_cursor
