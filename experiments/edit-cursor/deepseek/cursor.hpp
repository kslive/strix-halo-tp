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

namespace strix_rewrite::joined {
inline constexpr size radius=32,slack=2,context=512;
using alignment=std::array<size,context+40>;
static_assert(max_edits<256);
using evidence=std::array<std::uint8_t,context+40>;
struct link {
    size key=max_edits,lo=0,hi=0;
    bool holds(span original,size pos,const detail::book& rules)const noexcept{
        if(key>=rules.used)return false;
        const auto& prior=rules.data[key];
        for(size d=lo;d<=hi&&d<=pos;++d)
            if(prior.matches(original,pos-d))return true;
        return false;
    }
};
inline bool unchanged(const detail::phrase& rule,const alignment& at,size d)noexcept{
    if(!d||!at[d]||rule.from.size()>d)return false;
    if(rule.from.empty())return at[d+1]&&at[d+1]+1==at[d];
    for(size j=1;j<rule.from.size();++j)if(at[d-j]!=at[d]+j)return false;
    return true;
}
// An insertion may follow a variable-length identifier. If the left side
// has no stable nearby context, use an exact right boundary together with
// a verified earlier edit. Never use the right boundary alone.
inline bool anchored(const detail::phrase& rule,span prompt,size pos)noexcept{
    if(!rule.from.empty()||rule.votes<3||pos>prompt.size()||
       prompt.size()-pos<rule.right.size()||rule.right[0]<0||rule.right[1]<0)return false;
    for(size j=0;j<rule.right.size();++j)
        if(rule.right[j]>=0&&prompt[pos+j]!=rule.right[j])return false;
    return true;
}
inline link infer(span prompt,size idx,const detail::book& rules, size origin,size begin,
                  const evidence& observed,const alignment& at,bool right_only=false) noexcept {
    const auto& target=rules.data[idx];
    if(target.votes<2)return {};
    link found;
    for(size k=0;k<rules.used;++k){
        const auto& other=rules.data[k];
        if(k==idx||other.conflict||other.votes<2)continue;
        if(right_only&&(other.from.empty()||other.votes<3))continue;
        size lo=radius,hi=0,n=0;
        bool ok=true;
        for(size p=begin;p<origin&&ok;++p){
            if(observed[origin-p]!=idx+1)continue;
            size d=1;
            const size bound=std::min(p-begin,radius);
            for(;d<=bound;++d)if(observed[origin-p+d]==k+1&&other.matches(prompt,p-d))break;
            if(d>bound){
                if(bound==radius)ok=false;
                continue;
            }
            lo=std::min(lo,d);
            hi=std::max(hi,d);
            ++n;
        }
        if(!ok||n<2||hi-lo>2*slack||n+1<target.votes||(right_only&&n<3))continue;
        link rel{k,lo>slack?lo-slack:1,hi+slack};
        // Check the rule that would actually be applied at inference time.
        // Include negative examples, including exact copies with no edit.
        for(size p=begin;p<origin&&ok;++p){
            const auto offset=origin-p;
            if(observed[offset]==idx+1){
                if(p-begin>=rel.hi&&!rel.holds(prompt,p,rules))ok=false;
            }else if(unchanged(target,at,offset)&&rel.holds(prompt,p,rules)&&
                     (right_only?anchored(target,prompt,p):target.matches(prompt,p)))ok=false;
        }
        if(ok){
            if(found.key!=max_edits)return {};  // competing explanations
            found=rel;
        }
    }
    return found;
}
// The relation is learned only when a raw copy would conflict with an
// observed edit. Both substitutions need two independent observations.
// This routine never accepts a token or changes the live sampler.
inline candidate linked(span ids,token anchor,size boundary,size allowance) noexcept{
    if(allowance<6||allowance>max_block)return {};
    const auto site=locate(ids,anchor,boundary);
    if(!site)return {};
    const auto prompt=ids.first(boundary);
    const size n=std::min(context,ids.size()-boundary+1);
    std::array<token,context> tail{};
    std::copy(ids.end()-(n-1),ids.end(),tail.begin());
    tail[n-1]=anchor;
    span answer{tail.data(),n};
    size a=site,b=n,same=0,cost=0,steps=0;
    detail::book rules;
    alignment at{};
    evidence observed{};
    while(a&&b&&site-a<context+32&&steps<40){
        if(prompt[a-1]<0||answer[b-1]<0)return {};
        if(prompt[a-1]==answer[b-1]){--a;at[site-a]=b;--b;++same;continue;}
        const auto gap=detail::bridge(prompt.first(a),answer.first(b));
        if(!gap.in&&!gap.out)break;
        const size x=a-gap.in,y=b-gap.out;
        const auto before=prompt.subspan(x,gap.in),after=answer.subspan(y,gap.out);
        for(auto v:before)if(v<0)return {};
        for(auto v:after)if(v<0)return {};
        if(!rules.add(before,after,prompt,x))break;
        for(size j=0;j<rules.used;++j){
            if(detail::equal(before,rules.data[j].from)){
                observed[site-x]=static_cast<std::uint8_t>(j+1);
                break;
            }
        }
        a=x;b=y;cost+=gap.in+gap.out;++steps;
    }
    if(same<24||cost>same||steps<2)return {};
    std::array<token,6> distinct{};
    size used=0;
    for(token v:answer.subspan(b)){
        if(std::find(distinct.begin(),distinct.begin()+used,v)==distinct.begin()+used)
            distinct[used++]=v;
        if(used==distinct.size())break;
    }
    if(used<distinct.size())return {};
    std::array<bool,max_edits> disputed{};
    for(size i=0;i<rules.used;++i)disputed[i]=rules.data[i].conflict;
    for(size i=0;i<rules.used;++i){
        auto& e=rules.data[i];
        if(e.votes<2||e.conflict)continue;
        for(size p=a;p<site;++p)
            if(unchanged(e,at,site-p)&&e.matches(prompt,p)){e.conflict=true;break;}
    }
    std::array<link,max_edits> relations{};
    std::array<bool,max_edits> right_only{};
    for(size i=0;i<rules.used;++i){
        const auto& rule=rules.data[i];
        if(disputed[i])continue;
        if(rule.conflict)relations[i]=infer(prompt,i,rules,site,a,observed,at);
        if(rule.from.empty()&&rule.votes>=3&&rule.right[0]>=0&&rule.right[1]>=0&&
           std::none_of(rule.left.begin(),rule.left.end(),[](token t){return t>=0;})){
            relations[i]=infer(prompt,i,rules,site,a,observed,at,true);
            right_only[i]=relations[i].key!=max_edits;
        }
    }
    candidate out;
    for(size pos=site;pos<boundary&&out.n<allowance;){
        if(prompt[pos]<0)return {};
        const detail::phrase* chosen=nullptr;
        for(size i=0;i<rules.used;++i){
            const auto& rule=rules.data[i];
            const bool match=right_only[i]?anchored(rule,prompt,pos):rule.matches(prompt,pos);
            if(!match)continue;
            if(relations[i].key!=max_edits){
                if(!relations[i].holds(prompt,pos,rules))continue;
            }else if(rule.votes<2||rule.conflict){
                continue;
            }
            if(chosen)return {};
            chosen=&rule;
        }
        bool risky=false;
        if(!chosen){
            // Two different changes sharing an identical left context and
            // first token can signal another variant. Stop before it unless
            // a complete substitution was already established.
            size flags=0;
            for(size i=0;i<rules.used;++i){
                const auto& rule=rules.data[i];
                if(rule.from.empty()||rule.conflict||rule.from[0]!=prompt[pos])continue;
                bool left=true;
                for(size j=0;j<3;++j)left=left&&(rule.left[j]>=0&&rule.left[j]==prompt[pos-j-1]);
                if(left&&++flags>=2){risky=true;break;}
            }
            if(risky)break;
        }
        if(chosen){
            if(out.n+chosen->to.size()>allowance)break;
            out.first=std::min(out.first,out.n);
            for(auto v:chosen->to)out.ids[out.n++]=v;
            pos+=chosen->from.size();
            ++out.changes;
            if(!chosen->from.empty())continue;
        }
        if(out.n<allowance)out.ids[out.n++]=prompt[pos];
        ++pos;
    }
    if(!out.changes||out.n<6||out.first>=out.n)return {};
    return out;
}
} // namespace strix_rewrite::joined

namespace strix_rewrite::joined {
// If the edit itself contains the current anchor, the recent tokens can
// disagree with the prompt at every possible cursor. Try a preceding
// position only if the generated replacement exactly reproduces the
// intervening committed tokens and the current anchor.
inline candidate over_edit(span ids,token anchor,size boundary,size allowance)noexcept{
    if(ids.size()>1048576||boundary>ids.size()||ids.size()-boundary<24||anchor<0||
       allowance<6||allowance>max_block)return {};
    const auto window=std::min({size(6),ids.size()-boundary-23,max_block-allowance});
    for(size shift=1;shift<=window;++shift){
        const auto start=ids.size()-shift;
        const auto fix=linked(ids.first(start),ids[start],boundary,allowance+shift);
        if(fix.n<shift+6||fix.first>=shift||fix.ids[shift-1]!=anchor)continue;
        if(!std::equal(fix.ids.begin(),fix.ids.begin()+shift-1,ids.begin()+start+1))continue;
        candidate q;
        q.n=fix.n-shift;
        q.changes=fix.changes;
        q.first=fix.first;
        std::copy_n(fix.ids.begin()+shift,q.n,q.ids.begin());
        return q;
    }
    return {};
}
// If a proposal contradicts a copy, ask what the edit predictor would
// have emitted before seeing the most recent committed tokens. Require
// agreement across the anchor and beyond the first disagreement.
inline bool repeated(span ids,token anchor,size boundary,const candidate& q,size k,size skip) noexcept{
    if(boundary>ids.size() || ids.size()-boundary<skip || !skip || skip+q.n>max_block)return false;
    const auto at=ids.size()-skip;
    const auto before=ids.first(at);
    const auto draft=linked(before,ids[at],boundary,skip+q.n);
    if(draft.n<=skip+k || draft.ids[skip-1]!=anchor ||
       !std::equal(draft.ids.begin(),draft.ids.begin()+skip-1,ids.begin()+at+1))return false;
    return std::equal(draft.ids.begin()+skip,draft.ids.begin()+draft.n,q.ids.begin());
}
inline candidate advance(span ids,token anchor,size boundary,size allowance,span earlier)noexcept{
    if(allowance<6||allowance>max_block||earlier.size()>allowance)return {};
    const auto direct=linked(ids,anchor,boundary,allowance);
    const auto q=direct.n?direct:over_edit(ids,anchor,boundary,allowance);
    if(!q.n||earlier.empty())return q;
    if(q.n<earlier.size())return {};
    const auto n=static_cast<size>(std::mismatch(earlier.begin(),earlier.end(),q.ids.begin()).first-earlier.begin());
    if(n==q.n)return {};
    if(n!=earlier.size() && !repeated(ids,anchor,boundary,q,n,16))return {};
    candidate out=q;out.first=n;
    return out;
}
} // namespace strix_rewrite::joined
