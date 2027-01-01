// SPDX-License-Identifier: MIT
#pragma once
#include "drafts.hpp"

namespace st::relay {
struct Start {
    double ready = 0, load = 0;
    std::array<double,2> upload{},gb{};
    unsigned draft = 0;
    double read() const { return gb[0]+gb[1]; }
};
struct Launch {
    Text order;
    unsigned seed;
    Start before,after;
    size_t requests,correct;
};
struct Report {
    bool striped=false, qwen=false;
    std::vector<Launch> pairs;
    drafts::Pair primary,all;
    u64 messages=0,bytes=0;
    unsigned share=0;
    size_t faster=0;
    Start base,trial;
};
struct Spread {
    double low,high,omit_low,omit_high;
};
Spread stability(const Report& result);
Report verify(const Json& values, unsigned eighths);
Report verify_stripes(const Json& values);
Report verify_launches(const Json& values, unsigned eighths,bool striped,bool qwen=false);
Report verify_qwen(const Json& values);
Start qwen_start(const Json&,bool shared,size_t total,size_t correct,bool audit=false);
Start stripe_start(const Json&,bool split,size_t total,size_t correct,bool audit=false);
Text table(const Report& result,bool ru);
Text intro(const Report& result,bool ru);
Text chart(const Report& result,bool ru,bool narrow);
} // namespace st::relay
