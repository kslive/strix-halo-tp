#pragma once
#include "stream.hpp"
namespace st {
struct Suite{
    Json prompts,checks;
    Suite();
    std::vector<Json> plan(View model,View family,View suite,u32 budget)const;
    Words tasks(View family,View suite,u32 budget)const;
    Json spec(View model,View family,View task,u32 budget,bool large=false)const;
    std::optional<bool> grade(View task,const Stream& s)const;
    Json row(const Stream& s,const Json& spec,double seconds,bool compare=false)const;
};
Json settings(View family,bool thinking,u32 budget);
void sampled_plan(std::span<Json> requests,View temperature,std::optional<u32> seed);
Json variable_summary(std::span<const Json> rows,u32 limit);
Json long_summary(std::span<const Json> rows);
Json summary(std::span<const Json> rows,u32 limit=320);
void paired(const Json& trials,std::ostream& out);
void telemetry(const Json& trials,std::ostream& out);
}
