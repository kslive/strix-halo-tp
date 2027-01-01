// SPDX-License-Identifier: MIT
#pragma once
#include "../repeated-edits/measurements.hpp"
namespace st::edit_cursor {
using repeated_edits::StudyProfile;
inline constexpr std::array<StudyProfile,7> series{{
    {"a3b", "qwen4-gufo-pair", "Qwen4 35B A3B", "qwen", 4681, 7679},
    {"deepseek", "deepseek41-q2-pair", "DeepSeek V4.1 Flash", "deepseek", 2659, 5827},
    {"flash-q2", "qwen-fast-pair", "Qwen3.8 Flash Next Q2", "qwen", 3943, 8669},
    {"glm", "glm-pair", "GLM-5.3 Flash", "glm", 3767, 5947},
    {"muse", "glimmer-pair", "Muse Glimmer 1.5 30B", "muse", 4679, 7297},
    {"dense", "qwen-27b-pair", "Qwen3.8 27B", "qwen", 4241, 8863},
    {"flash-q4", "qwen-quality-pair", "Qwen3.8 Flash Next Q4", "qwen", 3943, 8669},
}};
} // namespace st::edit_cursor
