// SPDX-License-Identifier: MIT
#pragma once
#include "drafts.hpp"
namespace st::dialogue {
struct Study {
    Text id,model;
    unsigned gib=0;
    bool existing=false;
    drafts::Pair all,initial,follow,ab,ba,direct,branch;
    size_t live_hits=0,hits=0;
    u64 min_free_kib=0;
    double visible_speedup()const;
};
using List=std::vector<Study>;
Study inspect(const Json&);
Study verify(const Json&);
List published();
void verify_switch(const Json&,const Study&);
Text branch_summary(const List& list,bool ru);
Text switches(const List&,bool ru);
Text branch_chart(const List&,bool ru,bool phone);
Text table(const List&,bool ru);
Text chart(const List&,bool ru,bool phone);
} // namespace st::dialogue
