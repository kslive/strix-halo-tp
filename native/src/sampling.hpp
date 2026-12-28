// SPDX-License-Identifier: MIT
#pragma once
#include "pages.hpp"
namespace st::pages {
struct SamplingReport {
    Text speeds, checks;
    size_t answers{},graded{};
};
SamplingReport sampling(const Json& data,bool ru);
} // namespace st::pages
