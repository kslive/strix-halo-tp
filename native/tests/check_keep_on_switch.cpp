// SPDX-License-Identifier: MIT
#include "../../experiments/dialogue/keep-on-switch/reply_anchor.hpp"
#include <vector>
#include <stdexcept>
#include <limits>
#include <cstdlib>
#include <cstdio>
using namespace strix::history;
void need(bool x) { if (!x) std::abort(); }
int main() {
    std::size_t probes=0, eligible=0, outcomes=0;
    for (std::size_t start : {std::size_t{0},std::size_t{1},std::size_t{36},std::size_t{1037},
                               std::numeric_limits<std::size_t>::max()-140}) {
        for (std::size_t n=0;n<131;n++)
        for (std::size_t end : {start,start+n,start+1,start+n+1,start+n/2})
        for (unsigned f=0;f<64;f++) {
            Turn a{start,end,start+n,bool(f&1),bool(f&2),bool(f&4),bool(f&8),bool(f&16),bool(f&32)};
            const bool valid=f==35 && start && end>start && end-start<=n && n<=64;
            for (std::size_t back : {0,1,16,63,64,65,191}) {
                bool probed=false;
                bool deferred=defer_copy(a,[&](std::size_t upper,std::size_t lower) {
                    need(!probed && upper==start && lower>=1 && lower<=upper);
                    probed=true;
                    return back<=upper-lower;
                });
                need(valid==probed);
                need(deferred==(valid && back<start && back<=64));
                ++probes;
            }
            if (valid) ++eligible;
            need(!defer_copy(a,[](auto,auto)->bool{throw std::runtime_error("unavailable");}));
        }
    }
    for (std::size_t t=0;t<=100;t++)
    for (std::size_t u=0;u<=170;u++)
    for (bool due : {false,true}) {
        std::vector<int> a(t,1),b(u,1);
        need(substitutes(due,a,b)==(due && t>0 && u>t && u<=t+64));
        if(t && u) {
            b[std::min(t,u)-1]=0;
            need(!substitutes(due,a,b));
        }
        ++outcomes;
    }
    std::size_t plans=0;
    for (unsigned f=0;f<64;++f)
    for (std::size_t depth:{0,1,16,63,64,512,4096})
    for (std::size_t reply:{0,1,8,63,64,65,128})
    for (std::size_t behind:{0,1,8,64,65,127}) {
        ++plans;
        std::vector<int> p(depth,17),v(depth+reply,17);
        bool read=false;
        bool ok=can_wait(f&1,f&2,f&4,f&8,f&16,f&32,p,v,[&](std::size_t a,std::size_t b){
            need(depth==a && b>=1 && b<=a && !read);
            read=true;
            return a>=behind && a-behind>=b;
        });
        bool allowed=(f==6 || f==7) && depth>0 && reply>0 && reply<=64;
        need(read==(allowed && f==6));
        need(ok==(allowed && (f==7 || (depth>behind && reply+behind<=64))));
        if(depth) {
            v[depth-1]=0;
            need(!can_wait(f&1,f&2,f&4,f&8,f&16,f&32,p,v,[](auto,auto){return true;}));
        }
    }
    need(plans==18816);
    // Every short sequence of commits, live admissions, cold switches,
    // invalidation and failed indexing. A capture belongs only to its own
    // slot generation. Repeated admission cannot call it a second time.
    for(unsigned path=0;path<(1U<<18);++path){
        Pending pending;
        unsigned gen=0, wanted=0, actual=0;
        for(unsigned step=0;step<6;++step) {
            const unsigned op=(path>>(3*step))&7;
            if(op<2) {
                ++gen;wanted=gen;
                pending.stage([&actual,id=gen]{need(actual==0);actual=id;});
            } else if (op==2){
                pending.clear();wanted=0;
            } else {
                const bool cold=op&1, indexed=op&2;
                auto task=pending.take(cold,indexed);
                need(bool(task)==bool(wanted && cold && indexed));
                if(task)task();
                need(actual==(cold && indexed ? wanted : 0));
                need(!pending.take(true,true));
                actual=wanted=0;
            }
        }
    }
    std::size_t handoffs = 0;
    for (unsigned f=0; f<4; ++f)
        for (std::size_t x=0; x<142; ++x)
            for (std::size_t y=0; y<211; ++y) {
                const bool valid=f==2 && x>0 && y>x && y<=x+64;
                need(on_handoff(f&1, f&2, x, y)==valid);
                handoffs+=valid;
            }
    const auto top=std::numeric_limits<std::size_t>::max();
    need(on_handoff(false,true,top-64,top));
    need(!on_handoff(false,true,top,0));
    need(!on_handoff(false,true,top-65,top));
    need(handoffs==141*64);
    need(probes==1467200 && eligible && outcomes==34542);
    std::printf("checked %zu lookups and %zu replies, %zu eligible scopes\n",probes,outcomes,eligible);
}
