#pragma once
#include "common.hpp"
namespace st::routes {
struct Sample {
    std::vector<double> rates,first;
    double seconds=0;
    void append(double duration,double ttft);
    double pooled()const;
};
struct Comparison {
    std::array<Sample,2> samples;
    std::vector<double> changes;
    size_t wins=0;
};
struct Stats {
    Comparison all,code,prose;
    double lower=0,upper=0,p=0;
    void print(std::ostream& out)const;
};
Stats analyze(const Json& data);
Stats published();
}
