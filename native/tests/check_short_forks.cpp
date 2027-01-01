// SPDX-License-Identifier: MIT
#include "branch_prepare.hpp"
#include "../../experiments/dialogue/split_cost.hpp"
#include <limits>
#include <random>

using namespace st;
using namespace strix::history;

int main(){return command([]{
    const auto index=json(root()/"experiments/verified-drafts/profiles.json");
    auto recipe=verified_profile::parse(index,"glimmer-pair",root());
    auto add=[&](View id){verified_profile::defer_short_forks(recipe,id,root());};
    rejects([&]{add("deepseek41-q2-pair");});
    rejects([&]{verified_profile::defer_short_turns(recipe,"glimmer-pair",root());});
    for(auto id:{"qwen-fast-pair","qwen-quality-pair"}){
        auto flash=verified_profile::parse(index,id,root());
        rejects([&]{verified_profile::defer_short_forks(flash,id,root());});
        verified_profile::defer_short_turns(flash,id,root());
        rejects([&]{verified_profile::defer_short_turns(flash,id,root());});
    }
    add("glimmer-pair");
    rejects([&]{add("glimmer-pair");});
    constexpr auto big=std::numeric_limits<std::size_t>::max();
    static_assert(defer_fork({1,big,0,512,true,true,false,false}));
    static_assert(!defer_fork({big,big,0,512,true,true,false,false}));
    static_assert(!defer_fork({1,big,0,big,true,true,false,false}));
    static_assert(!defer_fork({512,5120,0,512,true,true,false,false}));
    static_assert(!defer_fork({511,2043,0,512,true,true,false,false}));
    static_assert(defer_fork({511,2044,0,512,true,true,false,false}));
    std::mt19937 gen(16);
    std::size_t selected=0;
    for(std::size_t i=0;i<8000;++i){
        std::size_t common=gen()%1536, prompt=gen()%8400, floor=gen()%1025;
        bool choose=common && common<floor && 4*common<=prompt && 2*floor<=prompt;
        for(unsigned bits=0;bits<32;++bits){
            Candidate p{common,prompt,bits&1U,floor,bool(bits&2),bool(bits&4),bool(bits&8),bool(bits&16)};
            bool actual=defer_fork(p);
            require(actual==(bits==6 && choose),"ineligible fork skipped");
            selected+=actual;
        }
    }
    require(selected>100,"insufficient coverage");
});}
