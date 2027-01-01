// SPDX-License-Identifier: MIT
#pragma once
#include "pages.hpp"
#include "drafts.hpp"

namespace st::pages {
// Keep API events and engine timers in separate comparisons. Use the same
// profile order in both figures even if the two workloads rank them differently.
struct Scoreboard {
    struct Row {
        Text name, id, study;
        std::optional<double> single;
        double pair;
        drafts::Pair engine;
    };
    std::vector<Row> rows;
    drafts::Pair total;
    std::map<Text,drafts::Pair> tasks;
    size_t singles{};
    Scoreboard(const List& active, const drafts::List& matched);
    Text chart(bool software, bool ru, bool phone) const;
    Text takeaway(bool software, bool ru) const;
    Text patches(bool ru) const;
    Text by_task(bool ru) const;
    Text contrast(bool ru) const;
};
}
