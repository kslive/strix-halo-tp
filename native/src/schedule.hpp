// SPDX-License-Identifier: MIT
#pragma once
#include "drafts.hpp"

namespace st::schedule {
struct Comparison {
    drafts::Study primary, depth;
};
// Reuse the original request builder and answer validator, including failures.
Comparison compare(const Json& primary, const Json& depth);
struct Bounds { double low, high; };
struct Estimate { double decode, elapsed; Bounds rate, saved; };
Estimate paired(const drafts::Study& primary, bool sampling=false);
Text additional(const std::vector<Comparison>& measured, bool ru);
Text chart(const std::vector<Comparison>& tests, bool ru, bool phone);
void require_improvement(const Comparison& study);
std::vector<Comparison> results();
drafts::List current(const drafts::List& original, const std::vector<Comparison>& measured);
} // namespace st::schedule
