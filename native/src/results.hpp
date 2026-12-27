#pragma once
#include "common.hpp"
namespace st {
struct Sample{
    Text task;
    double first,last,rate;
    u64 tokens;
    std::optional<bool> same;
    explicit Sample(const Json& r);
    double interval()const{return last-first;}
    void check(u64 expected)const;
};
struct Measurements{
    std::vector<Sample> samples;
    double central()const;
    double first_ms()const;
    double pooled()const;
    size_t matches()const;
    Measurements group(std::initializer_list<View> prefixes)const;
};
Measurements checked(const Json& rows,const Words& tasks,u64 tokens);
Words ordered_tasks(bool reverse_only=false);
}
