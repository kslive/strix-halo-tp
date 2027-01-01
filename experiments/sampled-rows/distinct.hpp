// SPDX-License-Identifier: MIT
#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <map>
#include <random>
#include <stdexcept>
#include <string>
#include <vector>

// Measure sensitivity to repeated inputs. Every call counts in the primary
// comparison. The second estimate averages each distinct request once.
namespace strix_distinct {
struct Observation {
    std::string input, task;
    bool correct[2];
    bool exact;
    int order;
};
struct Cluster {
    std::string task;
    unsigned rows=0,good[2]={},matched=0;
};
struct Totals {
    unsigned n=0,fixed=0,lost=0,matched=0,good[2]={};
    void add(const Observation& r) {
        ++n;
        for(int i=0;i<2;++i)good[i]+=r.correct[i];
        fixed+=!r.correct[0]&&r.correct[1];
        lost+=r.correct[0]&&!r.correct[1];
        matched+=r.exact;
    }
};
struct Report {
    Totals all;
    std::array<Totals,2> orders;
    std::map<std::string,Totals> tasks;
    unsigned groups=0,max_count=0,groups_fixed=0,groups_lost=0;
    double mean[2]={},weighted_change=0,lo=0,hi=0;
};
inline Report compare(const std::vector<Observation>& r) {
    if(r.empty()||r.size()>1024)throw std::invalid_argument("invalid sample count");
    Report out;
    std::map<std::string,Cluster> grouped;
    for(const auto& row:r){
        if(row.input.size()!=64||row.input.find_first_not_of("0123456789abcdef")!=std::string::npos||
           row.task.empty()||row.task.size()>48||row.order<0||row.order>1||
           (row.exact&&row.correct[0]!=row.correct[1]))
            throw std::invalid_argument("invalid observation");
        auto& g=grouped[row.input];
        if(g.rows&&g.task!=row.task)throw std::invalid_argument("ambiguous request");
        g.task=row.task;
        ++g.rows;
        for(int j=0;j<2;++j)g.good[j]+=row.correct[j];
        g.matched+=row.exact;
        out.max_count=std::max(out.max_count,g.rows);
        out.orders[row.order].add(row);
        out.tasks[row.task].add(row);
        out.all.add(row);
    }
    out.groups=static_cast<unsigned>(grouped.size());
    std::vector<double> changes;
    for(const auto& [key,v]:grouped){
        const double a=double(v.good[0])/v.rows,b=double(v.good[1])/v.rows;
        out.mean[0]+=a;out.mean[1]+=b;
        changes.push_back(100.*(b-a));
        out.groups_fixed+=b>a;
        out.groups_lost+=a>b;
    }
    for(double& m:out.mean)m=100.*m/out.groups;
    out.weighted_change=100.*(double(out.all.good[1])-out.all.good[0])/out.all.n;
    // Resample complete groups, retaining all copies of the input. This
    // describes variation across input hashes, not across model releases.
    constexpr unsigned draws=20000;
    std::mt19937_64 gen(132249);
    std::vector<double> boot(draws);
    const auto cutoff=std::uint64_t(0-out.groups*std::uint64_t(1))%out.groups;
    for(double& u:boot){
        for(unsigned j=0;j<out.groups;++j){
            std::uint64_t v;
            do {v=gen();}while(v<cutoff);
            u+=changes[v%out.groups];
        }
        u/=out.groups;
    }
    std::sort(boot.begin(),boot.end());
    out.lo=boot[draws/40];out.hi=boot[draws-1-draws/40];
    return out;
}
}  // namespace strix_distinct
