// SPDX-License-Identifier: MIT
#pragma once
#include "common.hpp"
namespace st::drafts {
struct Timing {
    double seconds=0, decode_ms=0;
    u64 tokens=0;
    std::vector<double> first;
    double rate() const;
    double median_first() const;
    void append(const Json& observation);
};
struct Pair {
    Timing base, patch;
    size_t n=0, ok=0, wins=0;
    double saved() const;
    double speedup() const;
    void append(const Json& a,const Json& b);
};
struct Study {
    Text id,model;
    std::map<Text,Pair> parts;
    const Pair& at(const Text& name)const{return parts.at(name);}
};
using List=std::vector<Study>;
void verify_pair(const Json& a,const Json& b,u64 limit,View name,u64 expected_cache=0);
Study verify(const Json& data);
List published();
Study verify_depth(const Json& data);
List published_depth();
Text depth_summary(const List& list,bool ru);
Text summary(const List& list,bool ru);
Text table(const List& list,bool ru);
Text chart(const List& list,bool ru,bool narrow);
Text by_task(const List& list,bool ru,bool narrow);
} // namespace st::drafts
