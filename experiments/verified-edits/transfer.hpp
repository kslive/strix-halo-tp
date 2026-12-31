// SPDX-License-Identifier: MIT
#pragma once
#include "table.hpp"
#include <array>

namespace st::edits {
inline const Words& short_tasks(){
    static const Words tasks{"edit_py","ledger","rename","tools","migration","records",
                             "array","deliver","bundle","schema","caps","calc"};
    return tasks;
}
struct ShortRow{
    Text task,request,response;
    bool passed;
    u64 wall,nt,prompt,cached,hits,offers;
};
using ShortSet=std::vector<ShortRow>;
inline std::array<ShortSet,2> check_short(const Json& runs){
    require(runs.is_array()&&runs.size()==2,"expected two short runs");
    std::array<ShortSet,2> out;
    std::set<Text> inputs;
    for(size_t j=0;j<2;++j){
        const auto& run=runs.at(j);
        const auto& cases=run.at("tests");
        require(run.is_object()&&run.size()==3&&count(run.at("seed"))==1287&&
                run.at("mode")==(!j?"dflash":"sampled")&&cases.is_array()&&cases.size()==short_tasks().size(),
                "invalid short suite");
        for(size_t i=0;i<cases.size();++i){
            const auto& row=cases.at(i);
            require(row.is_object()&&row.size()==15&&str(row.at("task"))==short_tasks()[i]&&
                    row.at("passed").is_boolean(),"unexpected short task");
            ShortRow t{short_tasks()[i],hash_id(row.at("request")),hash_id(row.at("response")),
                       row.at("passed").get<bool>(),count(row.at("wall_us")),count(row.at("nt")),
                       count(row.at("prompt")),count(row.at("cached")),
                       count(row.at("from_input")),count(row.at("offered"))};
            const auto first=count(row.at("first_us")),last=count(row.at("last_us"));
            const auto accepted=count(row.at("accepted")),proposed=count(row.at("proposed"));
            const auto regions=count(row.at("regions"));
            require(t.nt>0&&t.nt<=4096&&t.prompt>0&&t.prompt<=32768-t.nt&&t.cached<=t.prompt&&
                first>0&&first<=last&&last<=t.wall&&t.wall<600000000,"invalid short timing");
            require(t.hits<=t.offers&&t.hits<=accepted&&accepted<=t.nt&&accepted<=proposed&&
                    t.offers<=proposed&&accepted-t.hits<=proposed-t.offers&&
                    regions<=t.nt&&t.offers>=8*regions&&t.offers<=1023*regions&&
                    proposed-t.offers<=3*t.nt,"bad short proposal count");
            if(j==0){
                require(!regions&&inputs.insert(t.request).second,"contaminated reference");
            }else{
                const auto& ref=out[0].at(i);
                require(t.request==ref.request&&t.prompt==ref.prompt&&t.cached==ref.cached,"changed short input");
                if(t.response==ref.response)require(t.passed==ref.passed&&t.nt==ref.nt,"inconsistent short output");
            }
            out[j].push_back(std::move(t));
        }
    }
    require(runs.at(0).at("tests")!=runs.at(1).at("tests"),"duplicate short trial");
    return out;
}
inline Text short_report(const Json& runs,bool ru){
    const auto both=check_short(runs);
    const auto& a=both[0];const auto& b=both[1];
    std::ostringstream s;
    auto yes=[=](bool value){return value?(ru?"да":"yes"):(ru?"нет":"no");};
    u64 l=0,r=0,passed=0,correct=0,exact=0,active=0,hits=0,offers=0;
    for(size_t i=0;i<a.size();++i){
        l+=a[i].wall;r+=b[i].wall;
        passed+=a[i].passed;correct+=b[i].passed;
        exact+=a[i].response==b[i].response;
        active+=b[i].offers!=0;hits+=b[i].hits;offers+=b[i].offers;
    }
    s<<(ru?"Время 12 задач":"Time for 12 tasks")<<" **"<<duration(l,ru)<<" → "<<duration(r,ru)
     <<(ru?" с**. Верно ":" s**. Passed ")<<passed<<"/12 → "<<correct<<"/12. "
     <<(ru?"Совпало ":"Identical ")<<exact<<"/12. "
     <<(ru?"Предложения по исходному тексту появились в ":"Input spans were proposed in ")<<active
     <<(ru?" из 12 ответов.":" of 12 replies.");
    if(offers)s<<(ru?" GLM приняла ":" GLM accepted ")<<hits<<"/"<<offers<<(ru?" токенов.":" tokens.");
    s<<"\n\n"<<(ru?"| Задача | DFlash2, с | sampled, с | Верно до | Верно после | Совпало | Принято / предложено |\n":
            "| Task | DFlash2, s | sampled, s | Before pass | After pass | Identical | Accepted / offered |\n")
     <<"|:--|--:|--:|--:|--:|--:|--:|\n";
    for(size_t i=0;i<a.size();++i){
        const auto& t=b[i];
        s<<"| "<<t.task<<" | "<<duration(a[i].wall,ru)<<" | "<<duration(t.wall,ru)
         <<" | "<<yes(a[i].passed)<<" | "<<yes(t.passed)<<" | "<<yes(a[i].response==t.response)<<" | ";
        if(t.offers)s<<t.hits<<" / "<<t.offers;else s<<"—";
        s<<" |\n";
    }
    return s.str();
}
} // namespace st::edits
