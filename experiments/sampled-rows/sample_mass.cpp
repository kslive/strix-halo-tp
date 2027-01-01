// SPDX-License-Identifier: MIT
// Exercise the engine's own block verifier on point-mass proposals.
// For a known draft d at position i, the probability of a correction t != d
// at i is p_i(t) times the probability of the entire accepted prefix.
// Only prefixes that follow the draft are queried. A forced token, a banned
// token and a skewed three-way choice stress the residual path.
#include "src/families/qwen/qwen4exp_engine/mtp_sampling.hpp"
#include <algorithm>
#include <array>
#include <optional>
#include <cmath>
#include <cstdint>
#include <stdexcept>
#include <iostream>
#include <vector>
using namespace gufo::models::qwen4exp;
using namespace gufo::sampling;
namespace {
void require(bool v){if(!v)throw std::runtime_error("block verification changed");}
struct Stats {unsigned long long trials=0,events=0; double high=0;};
void test(std::size_t n,unsigned fixture,Stats& stats) {
    constexpr std::size_t vocab=5;
    constexpr unsigned draws=24000;
    SamplingConfig config;
    config.temperature=1;config.top_k=20;config.top_p=.95F;
    config.seed=std::int64_t(150271+n*97+fixture);
    SamplerState sampler(config);
    std::vector<MtpProposal> draft(n);
    std::vector<SamplingDistribution> rows;
    std::vector<double> probability(n*vocab+1);
    std::vector<unsigned> seen(n*vocab+1);
    double prefix=1;
    for(std::size_t i=0;i<n;++i){
        auto v=TokenId((fixture+i*3)%vocab);
        auto& q=draft[i];q.ids[0]=q.token=v;
        q.probabilities[0]=q.probability=1;q.size=1;
        double p=std::array<double,8>{.8,1,0,.98,.3,.001,.7,.5}[fixture];
        if(fixture==1 && i+1==n && n>1)p=0;
        if(fixture==4 && (i%2))p=1;
        if(fixture==6)p=(i%3==0)?.6:.97;
        std::vector<Probability> support;
        auto put=[&](TokenId token,double mass){
            if(mass>0)support.push_back({token,mass});
            if(token!=v)probability[i*vocab+token]=prefix*mass;
        };
        put(v,p);
        put((v+1)%vocab,(1-p)*.70);
        put((v+2)%vocab,(1-p)*.25);
        put((v+4)%vocab,(1-p)*.05);
        rows.emplace_back(std::move(support));
        prefix*=p;
    }
    probability.back()=prefix;
    for(unsigned j=0;j<draws;++j){
        std::size_t next=0;
        auto result=VerifyMtpBlock(vocab,draft,sampler,[&](std::size_t i)->std::optional<SamplingDistribution>{
            require(i==next++ && i<n);
            return rows[i];
        });
        require(result && result->accepted<=n);
        if(result->accepted<n){
            auto t=result->residual;
            require(t && *t<vocab && *t!=draft[result->accepted].token);
            ++seen[result->accepted*vocab+*t];
        }else{
            require(!result->residual);++seen.back();
        }
    }
    double sum=0;
    for(std::size_t i=0;i<seen.size();++i){
        const auto p=probability[i];
        sum+=p;
        if(p==0 || p==1)require(seen[i]==unsigned(p*draws));
        double err=std::abs(seen[i]-p*draws);
        double stdev=std::sqrt(draws*p*(1-p));
        require(err<=7*stdev+8);
        if(stdev>3)stats.high=std::max(stats.high,err/stdev);
        ++stats.events;
    }
    require(std::abs(sum-1)<1e-10);
    stats.trials+=draws;
}
}
int main(){
    Stats stats;
    for(auto width:{1,2,3,7,16,31,63,64})
        for(unsigned k=0;k<8;++k)test(width,k,stats);
    std::cout<<"checked "<<stats.trials<<" blocks, "<<stats.events
             <<" outcomes, max normalized error "<<stats.high<<'\n';
}
