// SPDX-License-Identifier: MIT
#pragma once
#include "../repeated-edits/measurements.hpp"
namespace st::edit_cursor {
using repeated_edits::StudyProfile;
inline constexpr std::array<StudyProfile,1> series{{
    {"a3b", "qwen4-gufo-pair", "Qwen4 35B A3B", "qwen", 4681, 7679},
}};
} // namespace st::edit_cursor
