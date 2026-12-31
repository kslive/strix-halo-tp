// SPDX-License-Identifier: MIT
#pragma once
#include "common.hpp"
namespace st::history {
struct Range {
    double low{}, high{};
    bool both_orders{};
};
using Report = std::map<Text, std::map<u64, Range>>;
Report summarize(const Json& rows);
Text table(const Report& report, bool ru);
Text chart(const Report& report, bool ru, bool small);
} // namespace st::history
