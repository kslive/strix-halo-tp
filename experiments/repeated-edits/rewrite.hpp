// SPDX-License-Identifier: MIT
#pragma once
#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <span>

// A lookup already located the source of the next copy. Walk backwards
// from that position through the confirmed continuation. Keep a small set
// of local replacements supported by distinct earlier occurrences. Apply
// them only inside the candidate block, with no cross-request state.
// Every returned token still requires normal verification by the model.
namespace strix_rewrite {
using token = std::int32_t;
using span = std::span<const token>;
using size = std::size_t;
inline constexpr size max_block=64, history_size=224, max_gap=6, max_edits=8;
struct candidate {
    std::array<token,max_block> ids{};
    size n=0, changes=0, first=max_block;
};
namespace detail {
struct phrase {
    span from,to;
    std::array<token,3> left{},right{};
    size votes=0;
    bool conflict=false;
    void observe(span prompt,size pos) noexcept {
        for(size d=0;d<left.size();++d){
            const auto a=prompt[pos-1-d],b=prompt[pos+from.size()+d];
            if(!votes){left[d]=a;right[d]=b;continue;}
            if(left[d]!=a)left[d]=-1;
            if(right[d]!=b)right[d]=-1;
        }
        ++votes;
    }
    bool matches(span prompt,size pos)const noexcept;
};
inline bool equal(span a,span b) noexcept {
    return a.size()==b.size()&&std::equal(a.begin(),a.end(),b.begin());
}
inline bool phrase::matches(span prompt,size pos)const noexcept {
    if(pos<left.size()||pos>prompt.size()||prompt.size()-pos<from.size()+right.size()||
       !equal(from,prompt.subspan(pos,from.size())))return false;
    bool l=false,r=false;
    for(size d=0;d<left.size();++d){
        if(left[d]>=0){if(prompt[pos-1-d]!=left[d])return false;l=true;}
        if(right[d]>=0){if(prompt[pos+from.size()+d]!=right[d])return false;r=true;}
    }
    return from.empty()?l&&r:l||r;
}
using aligned=std::array<size,history_size+40>;
struct book {
    std::array<phrase,max_edits> data{};
    size used=0;
    bool add(span src,span dst,span prompt,size pos) noexcept {
        for(size i=0;i<used;++i){
            auto& e=data[i];
            if(!equal(src,e.from))continue;
            if(!equal(dst,e.to)){e.conflict=true;return true;}
            e.observe(prompt,pos);
            return true;
        }
        if(used==max_edits)return false;
        auto& current=data[used++];
        current.from=src;current.to=dst;
        current.observe(prompt,pos);
        return true;
    }
    // A previous unchanged occurrence in the same context contradicts
    // this rule. Leave those tokens to the standard decoder.
    void check_copies(span prompt,size site,size begin,const aligned& at) noexcept {
        for(size i=0;i<used;++i){
            auto& e=data[i];
            if(e.votes<2||e.conflict)continue;
            for(size p=begin;p<site;++p){
                const size d=site-p;
                if(!at[d]||e.from.size()>d||!e.matches(prompt,p))continue;
                bool kept=true;
                if(e.from.empty())kept=at[d+1]&&at[d+1]+1==at[d];
                for(size j=1;j<e.from.size();++j)if(at[d-j]!=at[d]+j)kept=false;
                if(kept){e.conflict=true;break;}
            }
        }
    }
    const phrase* next(span prompt,size pos) const noexcept {
        const phrase* result=nullptr;
        for(size i=0;i<used;++i){
            const auto& e=data[i];
            if(e.votes<2||e.conflict||!e.matches(prompt,pos))continue;
            if(result)return nullptr;
            result=&e;
        }
        return result;
    }
};
struct gap {size in=0,out=0;};
// A unique smallest change must leave at least three matching tokens to
// its left. A repeated delimiter can make the alignment ambiguous.
inline gap bridge(span a,span b) noexcept {
    for(size sum=1;sum<=2*max_gap;++sum){
        gap g;
        for(size i=sum>max_gap?sum-max_gap:0;i<=std::min(max_gap,sum);++i){
            const size j=sum-i;
            if(i+3>a.size()||j+3>b.size())continue;
            const auto u=a.size()-i,v=b.size()-j;
            if(a[u-1]!=b[v-1]||a[u-2]!=b[v-2]||a[u-3]!=b[v-3])continue;
            if(g.in+g.out)return {};
            g={i,j};
        }
        if(g.in+g.out)return g;
    }
    return {};
}
} // namespace detail
inline candidate propose(span ids,token anchor,size boundary,size site,size limit) noexcept {
    if(ids.size()>1048576||anchor<0||limit<6||limit>max_block||
       boundary>ids.size()||ids.size()-boundary<23||site<24||site>=boundary||
       boundary-site<6)return {};
    const auto prompt=ids.first(boundary);
    const size n=std::min(history_size,ids.size()-boundary+1);
    std::array<token,history_size> tail{};
    std::copy(ids.end()-(n-1),ids.end(),tail.begin());
    tail[n-1]=anchor;
    span answer{tail.data(),n};
    if(!detail::equal(prompt.subspan(site-3,3),answer.last(3)))return {};
    size a=site,b=n,same=0,cost=0,steps=0;
    detail::book rules;
    detail::aligned at{};
    while(a&&b&&site-a<history_size+32&&steps<40){
        if(prompt[a-1]<0||answer[b-1]<0)return {};
        if(prompt[a-1]==answer[b-1]){--a;at[site-a]=b;--b;++same;continue;}
        const auto g=detail::bridge(prompt.first(a),answer.first(b));
        if(!g.in&&!g.out)break;
        const size x=a-g.in,y=b-g.out;
        const auto before=prompt.subspan(x,g.in),after=answer.subspan(y,g.out);
        for(auto v:before)if(v<0)return {};
        for(auto v:after)if(v<0)return {};
        if(!rules.add(before,after,prompt,x))break;
        a=x;b=y;cost+=g.in+g.out;++steps;
    }
    if(same<24||cost>same||steps<2)return {};
    // Repeated separators and low-entropy tails admit accidental alignments.
    std::array<token,6> distinct{};
    size used=0;
    for(token v:answer.subspan(b)){
        if(std::find(distinct.begin(),distinct.begin()+used,v)==distinct.begin()+used)
            distinct[used++]=v;
        if(used==distinct.size())break;
    }
    if(used<distinct.size())return {};
    rules.check_copies(prompt,site,a,at);
    candidate out;
    // The source cursor always advances, including after an insertion.
    for(size pos=site;pos<boundary&&out.n<limit;){
        if(prompt[pos]<0)return {};
        if(auto r=rules.next(prompt,pos)){
            if(out.n+r->to.size()>limit)break;
            out.first=std::min(out.first,out.n);
            for(auto v:r->to)out.ids[out.n++]=v;
            pos+=r->from.size();
            ++out.changes;
            if(!r->from.empty())continue;
        }
        if(out.n<limit)out.ids[out.n++]=prompt[pos];
        ++pos;
    }
    if(!out.changes||out.n<6||out.first>=out.n)return {};
    return out;
}
} // namespace strix_rewrite
