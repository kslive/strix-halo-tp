// SPDX-License-Identifier: MIT
#pragma once
#include "rewrite.hpp"

namespace strix_rewrite {
// Some decoders return a proposal without a source offset. Recover an
// offset from *committed* token IDs and the confirmed anchor alone.
// Bound work on repeated separators. Never choose between equal matches.
inline constexpr size scan_limit=4096, match_limit=96, candidate_limit=32, minimum=4;
inline size locate(span ids,token anchor,size boundary) noexcept {
    if(ids.size()>1048576||boundary>ids.size()||ids.size()-boundary<23||
       boundary<30||anchor<0)return 0;
    const auto window=std::min(match_limit,ids.size()-boundary+1);
    const auto lower=std::max(size(24),boundary-std::min(scan_limit,boundary));
    size best=0,result=0,seen=0;
    for(size site=boundary-6;site>=lower;--site){
        if(ids[site-1]!=anchor||ids[site-2]!=ids.back()||
           ids[site-3]!=ids[ids.size()-2]||ids[site-4]!=ids[ids.size()-3])continue;
        if(++seen>candidate_limit)return 0;
        size n=minimum;
        const size maxlen=std::min(site,window);
        while(n<maxlen&&ids[site-1-n]==ids[ids.size()-n])++n;
        if(n==best)result=0;
        if(n>best){best=n;result=site;}
    }
    return result;
}
inline candidate predict(span ids,token anchor,size boundary,size allowance) noexcept {
    if(allowance<6||allowance>max_block)return {};
    const auto start=locate(ids,anchor,boundary);
    if(!start)return {};
    return propose(ids,anchor,boundary,start,allowance);
}
} // namespace strix_rewrite
