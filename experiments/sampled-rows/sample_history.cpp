// SPDX-License-Identifier: MIT
// Verify candidate unions on the same core that scores speculative rows.
// No replacement sampler. Rebuild tentative histories in groups of seven,
// then compare them to the complete distribution at each prefix.
#include "src/families/qwen/qwen4exp_engine/mtp_sampling.hpp"
#include <array>
#include <cmath>
#include <cstdint>
#include <stdexcept>
#include <iostream>
#include <random>
#include <bit>
#include <vector>
#include <algorithm>
#include <optional>
#include <numeric>
using namespace gufo::models::qwen4exp;
using namespace gufo::sampling;
namespace {
void checked(bool flag,int line){if(!flag)throw std::runtime_error("history check failed at "+std::to_string(line));}
#define require(flag) checked((flag),__LINE__)
bool exact(const SamplingDistribution& a,const SamplingDistribution& b) {
    if(a.entries().size()!=b.entries().size())return false;
    for(std::size_t i=0;i<a.entries().size();++i){
        auto x=a.entries()[i], y=b.entries()[i];
        if(x.token!=y.token||std::bit_cast<std::uint64_t>(x.value)!=std::bit_cast<std::uint64_t>(y.value))
            return false;
    }
    return true;
}
void run(){
    std::mt19937 rnd(8711394);
    std::size_t compact=0,fallback=0,pairs=0,penalized=0,padded=0,bad_union=0;
    for(unsigned batch=0;batch<1000;++batch){
        const unsigned n=std::array<unsigned,10>{1,4,6,7,8,14,15,28,40,63}[batch%10];
        const unsigned vocab=71+rnd()%600;
        SamplingConfig cfg;
        cfg.temperature=.7f; cfg.top_p=.8f; cfg.top_k=(batch%37?20:0);
        cfg.presence_penalty=std::array<float,5>{.05f,.7f,1.5f,1.9f,2.f}[(batch/10)%5];
        cfg.seed=77+batch;
        SamplerState base(cfg);
        for(unsigned j=0,k=rnd()%182;j<k;++j)base.Accept(TokenId(rnd()%vocab));
        std::vector<std::vector<float>> values(n,std::vector<float>(vocab));
        std::vector<MtpProposal> draft(n);
        std::vector<std::vector<LogitCandidate>> groups(n);
        for(std::size_t i=0;i<n;++i){
            auto& row=values[i];
            unsigned id=(batch%7==0)?unsigned(i%2):rnd()%vocab;
            for(float& x:row)x=(int(rnd()%277)-138)*.0078125f;
            row[id]+=(batch%3==0)?8.0f:1.75f;
            draft[i].ids[0]=draft[i].token=static_cast<TokenId>(id);
            draft[i].probability=draft[i].probabilities[0]=1;
            draft[i].size=1;
        }
        auto tentative=base;
        for(std::size_t step=0;step<n;step+=7){
            auto piece=tentative;
            for(std::size_t i=step;i<std::min(step+7,std::size_t(n));++i){
                auto& row=values[i];
                auto& cand=groups[i];
                std::vector<unsigned> idx(vocab); std::iota(idx.begin(),idx.end(),0);
                // Mirror VerificationCandidateTileKernel, including the
                // exclusion of every penalized ID before the top-k pass.
                std::vector<unsigned char> banned(vocab);
                for(const auto& item:piece.penalties())banned.at(item.token)=1;
                std::erase_if(idx,[&](unsigned id){return banned[id]!=0;});
                const auto retain=std::min(idx.size(),kMtpCandidates);
                std::partial_sort(idx.begin(),idx.begin()+retain,idx.end(),[&](unsigned a,unsigned b){
                    return row[a]==row[b]?a<b:row[a]>row[b];
                });
                for(std::size_t j=0;j<retain;++j)
                    cand.push_back({TokenId(idx[j]),row[idx[j]]});
                padded+=retain<kMtpCandidates;
                cand.resize(kMtpCandidates,LogitCandidate{UINT32_MAX,-INFINITY});
                for(auto& p:piece.penalties())cand.push_back({p.token,row[p.token]});
                penalized+=piece.penalties().size();
                piece.Accept(draft[i].token);
            }
            for(std::size_t i=step;i<std::min(step+7,std::size_t(n));++i)tentative.Accept(draft[i].token);
        }
        auto history=base;
        std::vector<SamplingDistribution> full,partial;
        for(unsigned i=0;i<n;++i){
            full.push_back(history.Distribution(values[i]));
            auto attempt=history.TryDistributionFromCandidates(groups[i],kMtpCandidates);
            if(attempt){++compact;require(exact(*attempt,full.back()));partial.push_back(*attempt);}
            else {++fallback;partial.push_back(history.Distribution(values[i]));}
            if (i==0 && cfg.top_k>0){
                // Negative control. A raw top-64 without the exclusion
                // can let penalized tokens crowd out the real winners.
                std::vector<LogitCandidate> wrong;
                for(TokenId v=0;v<vocab;++v)wrong.push_back({v,values[i][v]});
                std::partial_sort(wrong.begin(),wrong.begin()+kMtpCandidates,wrong.end(),
                    [](const auto& a,const auto& b){return a.value==b.value?a.token<b.token:a.value>b.value;});
                wrong.resize(kMtpCandidates);
                for(auto& p:history.penalties())wrong.push_back({p.token,values[i][p.token]});
                auto check=history.TryDistributionFromCandidates(wrong,kMtpCandidates);
                bad_union+=check && !exact(*check,full.back());
            }
            history.Accept(draft[i].token);
        }
        auto a=base,b=base;
        for(unsigned r=0;r<32;++r){
            auto first=VerifyMtpBlock(vocab,draft,a,[&](std::size_t i)->std::optional<SamplingDistribution>{return full[i];});
            auto second=VerifyMtpBlock(vocab,draft,b,[&](std::size_t i)->std::optional<SamplingDistribution>{return partial[i];});
            require(first&&second&&first->accepted==second->accepted&&first->residual==second->residual);
            require(*a.mutable_rng_state()==*b.mutable_rng_state());++pairs;
        }
    }
    std::cout<<"compact="<<compact<<" fallback="<<fallback<<" penalty entries="<<penalized<<" paired blocks="<<pairs<<" padded="<<padded<<" negative="<<bad_union<<std::endl;
    require(compact>12000 && fallback>0 && pairs==32000 && penalized>200000 && padded>0 && bad_union>0);
}
}
int main(){try{run();}catch(const std::exception& e){std::cerr<<e.what()<<std::endl;return 3;}}
