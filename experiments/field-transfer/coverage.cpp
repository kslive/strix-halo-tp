// SPDX-License-Identifier: MIT
#include "field_tokens.hpp"
#include "heldout.hpp"
#include <iostream>
#include <stdexcept>
using namespace strix_weave;
int main(){
    for(const text name:{"rust","cmake","ordered","config","selected","schema"}){
        size attempts=0,proposed=0,valid=0,correct=0,bytes=0,any=0;
        for(const unsigned seed:{8372u,4573u,317u,9109u,11750u,20153u,37919u,68232u}){
            const auto [query,reply]=heldout::sample(name,seed,41);
            if(reply.size()<72||query.size()<160)throw std::runtime_error("short fixture");
            for(size i=72;i<reply.size();i+=7){
                ++attempts;
                const view done=view(reply).substr(0,i);
                const auto known=done.substr(done.size()>512?done.size()-512:0);
                if(!potential(known))continue;
                const auto draft=propose(query,known);
                if(draft.empty())continue;
                auto expected=view(reply).substr(i);
                ++proposed;
                if(expected.starts_with(draft))++valid;
                auto count=std::min<size>(60,draft.size());
                size k=0;
                for(;k<count&&k<expected.size();++k)if(expected[k]!=draft[k])break;
                bytes+=count;correct+=k;any+=k==count;
            }
        }
        if(!(valid<=any&&any<=proposed&&correct<=bytes&&bytes<=proposed*60&&proposed<=attempts))
            throw std::runtime_error("inconsistent counters");
        std::cout<<name<<" starts "<<attempts<<" offers "<<proposed<<" match "<<valid<<" first60 "<<any<<" bytes "<<correct<<"/"<<bytes<<"\n";
    }
}
