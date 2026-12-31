// SPDX-License-Identifier: MIT
#pragma once
#include "../verified-edits/table.hpp"
#include <array>
#include <cmath>

namespace st::fields {
struct Reply {
    Text task,request,response,finish;
    bool passed=false;
    u64 prompt=0,cached=0,tokens=0,first=0,last=0,elapsed=0;
    u64 accepted=0,proposed=0,hits=0,offers=0,spans=0,field_hits=0,field_offers=0;
    double rate()const{
        return tokens>1&&last>first?(tokens-1)*1e6/static_cast<double>(last-first):0;
    }
    double effective()const{return tokens*1e6/static_cast<double>(elapsed);}
};
struct Pair {
    u64 seed=0;
    std::array<Reply,11> control,fields;
    bool trace=false;
};
inline const Words& names(){
    static const Words keys{"form_binding","form_event","form_ledger","form_array","form_table","form_switch",
                            "flagged","tools","exclude","en_sky","ts_queue"};
    return keys;
}
inline Reply read_reply(const Json& row,size_t n,bool trace){
    require(row.is_object()&&row.size()==17&&row.at("passed").is_boolean()&&n<names().size(),"invalid reply");
    Reply r;
    r.task=str(row.at("task"));r.passed=row.at("passed").get<bool>();
    r.finish=str(row.at("finish"));
    require(r.task==names()[n]&&one_of(r.finish,{"length","stop","tool_calls"}),"wrong task or exit");
    r.request=edits::hash_id(row.at("request"));r.response=edits::hash_id(row.at("response"));
    auto get=[&](View key){return count(row.at(Text(key)));};
    r.prompt=get("prompt");r.cached=get("cached");r.tokens=get("tokens");
    r.first=get("first_us");r.last=get("last_us");r.elapsed=get("wall_us");
    r.accepted=get("accepted");r.proposed=get("proposed");
    r.hits=get("hits");r.offers=get("offers");r.spans=get("spans");
    require(r.prompt>0&&r.tokens>0&&r.tokens<=2048&&r.prompt<=32768-r.tokens&&r.cached<=r.prompt,
            "invalid token counts");
    require(r.first>0&&r.last>=r.first&&r.elapsed>=r.last&&r.elapsed<=510000000,"invalid time order");
    if(n<6)require(r.cached==0&&(!r.passed||r.finish=="stop"),"unverified transformation");
    if(n>=9)require(r.tokens==320&&r.finish=="length"&&r.passed,"short open reply");
    require(r.hits<=r.accepted&&r.accepted<=r.tokens&&r.hits<=r.offers&&r.offers<=r.proposed&&
            r.accepted-r.hits<=r.proposed-r.offers&&r.spans<=r.tokens&&8*r.spans<=r.offers&&
            r.offers<=1023*r.spans&&r.proposed-r.offers<=3*r.tokens,"broken draft counts");
    const auto& derived=row.at("by_fields");
    if(trace){
        require(derived.is_array()&&derived.size()==2,"missing field counters");
        r.field_hits=count(derived[0]);r.field_offers=count(derived[1]);
        require(r.field_hits<=r.field_offers&&r.field_hits<=r.hits&&r.field_offers<=r.offers&&
                r.hits-r.field_hits<=r.offers-r.field_offers,"broken field counters");
    }else require(derived.is_null(),"no trace on this run");
    return r;
}
inline std::vector<Pair> check(const Json& data){
    require(data.is_array()&&data.size()==2,"expected both orders");
    std::vector<Pair> trials;
    std::set<Text> requests;
    for(size_t order=0;order<2;++order){
        const auto& sample=data.at(order);
        require(sample.is_object()&&sample.size()==5&&sample.at("audit").is_boolean(),"unexpected fields");
        auto& p=trials.emplace_back();
        p.seed=count(sample.at("seed"));p.trace=sample.at("audit").get<bool>();
        require(p.seed==(order?2197:7814)&&p.trace==(order==0)&&sample.at("first")==Text(order?"control":"fields"),
                "unexpected seed, trace or order");
        const auto& a=sample.at("control");const auto& b=sample.at("fields");
        require(a.is_array()&&a.size()==11&&b.is_array()&&b.size()==11&&a!=b,"broken comparison");
        for(size_t k=0;k<a.size();++k){
            const auto idx=order?10-k:k;
            auto& x=p.control[k];auto& y=p.fields[k];
            x=read_reply(a[idx],k,false);y=read_reply(b[idx],k,p.trace);
            require(x.request==y.request&&x.prompt==y.prompt&&x.cached==y.cached,"changed prompt or cache");
            if(k<9)require(requests.insert(x.request).second,"same generated input");
            if(x.response==y.response)require(x.passed==y.passed&&x.tokens==y.tokens&&x.finish==y.finish,
                                              "changed grading");
            if(order&&k>=9)require(trials[0].fields[k].request==x.request,"open prompts changed");
        }
    }
    return trials;
}
inline double median(std::vector<double> values){
    require(!values.empty(),"no samples");
    std::sort(values.begin(),values.end());
    return (values[values.size()/2]+values[(values.size()-1)/2])/2.;
}
inline Text comparison(const std::vector<Pair>& trials,bool ru){
    std::ostringstream s;
    s<<(ru?"| Данные | Задание | Верно | Совпало | Токены | Выдача, ток/с | С вводом, ток/с | Время, с | Принято по полям |\n":
            "| Seed | Task | Pass | Exact | Tokens | Decode, tok/s | With input, tok/s | Time, s | Field hits / offers |\n")
     <<"|--:|:--|:--|:--|--:|--:|--:|--:|--:|\n";
    auto ok=[&](bool val){return val?(ru?"да":"yes"):(ru?"нет":"no");};
    auto rate=[&](double v){return v>0?edits::decimal(v,2,ru):Text("—");};
    for(const auto& p:trials){
        for(size_t k=0;k<p.control.size();++k){
            const auto& a=p.control[k];const auto& b=p.fields[k];
            s<<"| "<<p.seed<<" | "<<a.task<<" | ";
            if(k<9)s<<ok(a.passed)<<" → "<<ok(b.passed);
            else s<<"—";
            s<<" | "<<ok(a.response==b.response)<<" | "<<a.tokens<<" → "<<b.tokens<<" | "
             <<rate(a.rate())<<" → "<<rate(b.rate())<<" | "<<rate(a.effective())<<" → "<<rate(b.effective())
             <<" | "<<edits::duration(a.elapsed,ru)<<" → "<<edits::duration(b.elapsed,ru)<<" | ";
            if(p.trace)s<<b.field_hits<<" / "<<b.field_offers;else s<<"—";
            s<<" |\n";
        }
    }
    return s.str();
}
} // namespace st::fields
