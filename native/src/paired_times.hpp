// SPDX-License-Identifier: MIT
#pragma once
#include "common.hpp"
namespace st::paired_times {
// Keep repeat measurements together. Each pair holds the total decode
// time for one task at the same output length under the two settings.
template<size_t N> using Clusters=std::array<std::array<double,2>,N>;
struct Estimate { double lower{},upper{},p{}; };
template<size_t N> Estimate analyze(const Clusters<N>& groups) {
    static_assert(N>0&&N<=16);
    for(const auto& row:groups)
        for(double t:row)
            require(t>0&&std::isfinite(t),"invalid task duration");
    Estimate out;
    // Deterministic 32-bit LCG for portable percentile ranks. N draws per sample.
    u32 seed=26219;
    std::vector<double> values(50000);
    for(double& x:values){
        double a=0,b=0;
        for(size_t draw=0;draw<groups.size();++draw){
            seed=1664525u*seed+1013904223u;
            auto [c,d]=groups[(u64(seed)*groups.size())>>32];a+=c;b+=d;
        }
        x=100*(a/b-1);
    }
    std::sort(values.begin(),values.end());
    out.lower=values[1249];out.upper=values[48749];
    // Two-sided sensitivity check under exchangeable labels within each prompt.
    auto magnitude=[&](size_t mask){
        double sum=0;
        for(size_t j=0;j<groups.size();++j)
            sum+=(mask&(1u<<j)?-1:1)*(groups[j][0]-groups[j][1]);
        return std::abs(sum);
    };
    double observed=magnitude(0);size_t n=0;
    for(size_t mask=0;mask<(size_t{1}<<N);++mask)n+=magnitude(mask)+1e-10>=observed;
    out.p=double(n)/(size_t{1}<<N);
    return out;
}

// Holm's step-down correction. Preserve the input order for rendering.
inline std::vector<double> holm(const std::vector<double>& p) {
    std::vector<size_t> order(p.size());
    std::iota(order.begin(),order.end(),size_t{0});
    for(double value:p)require(value>=0&&value<=1,"invalid probability");
    std::sort(order.begin(),order.end(),[&](size_t a,size_t b){return p[a]<p[b];});
    std::vector<double> result(p.size());
    double running=0;
    for(size_t i=0;i<order.size();++i) {
        running=std::min(1.0,std::max(running,(order.size()-i)*p[order[i]]));
        result[order[i]]=running;
    }
    return result;
}
} // namespace st::paired_times
