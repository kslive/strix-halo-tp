// SPDX-License-Identifier: MIT
#pragma once
#include "schedule.hpp"

namespace st::partition {
struct Timers {
    double prompt=0, first=0, full=0, decode=0;
    void append(const Json& value);
    void merge(const Timers& t);
};
struct Sample {
    size_t n=0, passed=0, wins=0;
    Timers base, patch;
    void append(const Json& row);
    void merge(const Sample& s);
    Timers saving() const;
};
struct Trial {
    std::map<Text,Sample> rows;
    Timers lower, upper;
    const Sample& at(const Text& label) const { return rows.at(label); }
};
// Warm-up is omitted. Each replicate selects whole tasks with both orders.
Trial compare(const Json& responses, const Json& longer, unsigned min_rows);
void validate(const Trial& t);
Text table(const Trial& t, bool ru);
Text tail_table(const Json& longer,const Json& data,bool ru);
Text chart(const Trial& t,bool ru,bool phone);
} // namespace st::partition
