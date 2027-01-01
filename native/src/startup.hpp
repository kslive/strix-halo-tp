// SPDX-License-Identifier: MIT
#pragma once
#include "drafts.hpp"
namespace st::startup {
struct Run {
    Text order;
    u64 seed, ms_before, ms_after, bytes_before, bytes_after;
    size_t answers, passed;
};
struct Study {
    Text id,model;
    std::vector<Run> runs;
    u64 rows, checked;
    double seconds(bool after) const;
    double gib(bool after) const;
    double saved() const;
};
using List=std::vector<Study>;
Study verify(const Json&);
void include_retests(Study&,const Json&);
List published();
Text readiness(const List&,const Json&,bool ru);
Text table(const List&,bool ru);
Text chart(const List&,bool ru,bool phone);
} // namespace st::startup
