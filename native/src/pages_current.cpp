// SPDX-License-Identifier: MIT
// Only promote a complete set of serving checks from one named profile.
// The earlier single-host measurements and the original API report stay intact.
#include "ahead_report.hpp"
#include "pages.hpp"
#include "bench.hpp"
#include <map>
#include <set>

namespace st::pages {
// Keep the read-ahead experiment immutable. Apply the latest API measurements
// only to the serving snapshots, after checking every prompt and verdict.
Json api_snapshots(){
    const auto dir=root()/"experiments/verified-drafts/api";
    Json data=Json::object();
    for(const auto& item:fs::directory_iterator(dir)){
        if(item.path().extension()!=".json")continue;
        auto id=item.path().stem().string();
        require(!data.contains(id),"duplicate serving snapshot");
        data[id]=json(item.path());
    }
    return data;
}

// DeepSeek has a separate baseline and no read-ahead comparison group.
// Require a contemporary pair on all three suites before replacing the
// serving rate. The old 1M result remains validated by deployment().
Measurements deep_retest(const Json& file){
    const Text alias="deepseek41-q2-pair";
    require(file.is_object() && file.size()==5 && str(file.at("model"))==deep &&
        str(file.at("profile"))=="split-ahead-2" && str(file.at("alias"))==alias &&
        file.at("sets").size()==3 && file.at("control").size()==3,
        "expected the DeepSeek TP control and retest");
    const Suite suite;
    Measurements m;
    const auto order=ordered_tasks(false);
    for(const Text name:{"speed","smoke","quality"}){
        const auto plan=suite.plan(alias,"deepseek",name,0);
        const auto& original=file.at("control").at(name);
        const auto& live=file.at("sets").at(name);
        const bool speed=name=="speed";
        require(plan.size()==(speed?21U:name=="smoke"?5U:49U) &&
                str(plan.front().at("task"))=="warm","invalid DeepSeek retest plan");
        for(auto pack:{&live,&original}){
            require(pack->size()==4,"unexpected DeepSeek evidence");
            for(auto key:{"rows","cached","requests","reason"}){
                const auto& v=pack->at(key);
                require(v.is_array() && v.size()+1==plan.size(),"partial DeepSeek retest");
                if(Text(key)!="rows")require(v==live.at(key),"DeepSeek comparison metadata changed");
            }
        }
        for(size_t j=0;j+1<plan.size();++j){
            const auto& req=plan.at(j+1);
            const auto& row=live.at("rows").at(j);
            const auto& ref=original.at("rows").at(j);
            require(row.is_array() && ref.is_array() && row.size()==9 && ref.size()==9 &&
                    req.at("task")==row.at(0) && count(row.at(1))>0 && count(row.at(2))>0 &&
                    count(row.at(2))<=count(req.at("body").at("max_tokens")) &&
                    count(row.at(1))+count(row.at(2))<=1048576 &&
                    one_of(str(row.at(5)),{"stop","length","tool_calls"}) &&
                    is_hash(str(row.at(6)),64) && count(live.at("cached").at(j))<=count(row.at(1)) &&
                    is_hash(str(live.at("reason").at(j)),64) &&
                    sha256(req.at("body").dump())==str(live.at("requests").at(j)),
                    "wrong DeepSeek request or response");
            for(auto field:{0,1,2,5,6,7,8})
                require(row.at(field)==ref.at(field),"DeepSeek control mismatch");
            for(auto p:{&row,&ref}){
                const auto t=real(p->at(3)),end=real(p->at(4));
                require(t>0 && end>=t && end<600,"DeepSeek timings outside bounds");
                if(!speed){
                    require(p->at(7).is_boolean(),"missing DeepSeek grade");
                    continue;
                }
                require(order.at(j)==str(p->at(0)) && count(p->at(2))==320 &&
                        count(p->at(8))==0 && p->at(7).is_null() &&
                        str(p->at(5))=="length" && end>t,"invalid DeepSeek sample");
                Sample s(Json{{"task",p->at(0)},{"tokens",320},{"first",t},{"last",end},
                              {"rate",319.0/(end-t)},{"same",true}});
                s.check(320);
                if(p==&row)m.samples.push_back(std::move(s));
            }
        }
    }
    require(m.samples.size()==20,"incomplete DeepSeek API retest");
    return m;
}

// Expose the paired 320-token rates separately from the mixed engine tests.
// Each row has its own control. Do not compare across the two rounds.
Text deep_pairs(const Json& previous,const Json& current,bool ru){
    auto number=[ru](double x,int precision=2){
        auto v=fixed(x,precision);
        if(ru) std::replace(v.begin(),v.end(),'.',',');
        return v;
    };
    auto show=[&](Text title,const Json& test){
        auto b=deep_retest(test);
        Json reverse=test;
        reverse.at("sets").swap(reverse.at("control"));
        auto a=deep_retest(reverse);
        auto scores=[&](Text group){
            const auto& rows=test.at("sets").at(group).at("rows");
            size_t correct=0;
            for(const auto& row:rows)if(row.at(7).get<bool>())++correct;
            return std::to_string(correct)+"/"+std::to_string(rows.size());
        };
        const auto speed=100*(b.central()/a.central()-1);
        return "| "+title+" | "+number(a.central())+" → "+number(b.central())+
               " | "+(speed>0?"+":"")+number(speed)+"% | "+number(a.first_ms(),1)+
               " → "+number(b.first_ms(),1)+" | "+scores("smoke")+" | "+scores("quality")+" |\n";
    };
    Text table=ru ?
        "| Пара сборок | API, ток/с | Изменение | Первый токен, мс | Быстрые проверки | Задания |\n" :
        "| Build pair | API, tok/s | Change | First token, ms | Smoke | Checks |\n";
    table+="|---|---:|---:|---:|---:|---:|\n";
    table+=show(ru?"Исходная → A":"Original → A",previous);
    table+=show("A → B",current);
    return table;
}

List serving(List list,const Json& history,const Json& snapshots) {
    auto readers=snapshots;
    if(readers.contains(deep)){
        auto entry=std::find_if(list.begin(),list.end(),[](const auto& m){return m.id==deep;});
        require(entry!=list.end(),"DeepSeek API retest without model");
        entry->pair=deep_retest(readers.at(Text(deep)));
        readers.erase(Text(deep));
    }
    return current(std::move(list),refreshed(history,readers));
}

Json refreshed(Json history,const Json& snapshots){
    const std::map<Text,Text> aliases={
        {Text(q4),"qwen4-gufo-pair"},{Text(uncensored),"qwen4-uncensored-pair"},
        {Text(fast),"qwen-fast-pair"},{"qwen38-flash-next-q4","qwen-quality-pair"},
        {"qwen38-27b","qwen-27b-pair"},{Text(glm),"glm-pair"},{Text(muse),"glimmer-pair"}};
    std::map<Text,std::set<Text>> seen;
    const Suite suite;
    require(snapshots.is_object(),"expected snapshots keyed by model");
    for(const auto& pair:history.at("comparisons")){
        if(str(pair.at("stage"))!="api")continue;
        auto& run=history.at("runs").at(str(pair.at("after").at(0)));
        const auto id=str(run.at("model")),name=str(run.at("suite"));
        if(!snapshots.contains(id))continue;
        const auto& file=snapshots.at(id);
        const bool paired=file.contains("control");
        require(aliases.contains(id) && file.size()==(paired?5U:4U) && str(file.at("model"))==id &&
                file.at("profile")==run.at("profile") && str(file.at("alias"))==aliases.at(id) &&
                file.at("sets").size()==3 && one_of(name,{"speed","smoke","quality"}) &&
                seen[id].insert(name).second,"API model, profile or suite mismatch");
        const auto& data=file.at("sets").at(name);
        const auto& rows=data.at("rows");
        const auto plan=suite.plan(aliases.at(id),id==muse?"muse":id==glm?"glm":"qwen",name,0);
        require(data.size()==4 && rows.is_array() && rows.size()==run.at("rows").size() &&
                plan.size()==rows.size()+1 && plan.front().at("task")=="warm","partial API series");
        for(auto key:{"cached","requests","reason"})
            require(data.at(key).is_array() && data.at(key).size()==rows.size(),"incomplete request metadata");
        // A historical response can differ after a deployment change. Require a
        // full contemporary reference on the same requests, including reasoning.
        auto& control=history.at("runs").at(str(pair.at("before").at(0)));
        if(paired){
            const auto& ref=file.at("control").at(name);
            require(file.at("control").size()==3 && ref.size()==4 &&
                    ref.at("rows").is_array() && ref.at("rows").size()==rows.size() &&
                    ref.at("requests")==data.at("requests") && ref.at("reason")==data.at("reason") &&
                    ref.at("cached")==data.at("cached"),"incomplete or different current control");
            control["rows"]=ref.at("rows");
            control["cached"]=ref.at("cached");
        }
        for(size_t i=0;i<rows.size();++i){
            const auto& row=rows.at(i);
            const auto& ref=(paired?control:run).at("rows").at(i);
            const auto& req=plan.at(i+1);
            require(row.size()==9 && row.at(0)==req.at("task") && row.at(1)==run.at("rows").at(i).at(1) &&
                    sha256(req.at("body").dump())==str(data.at("requests").at(i)) &&
                    is_hash(str(data.at("reason").at(i)),64) &&
                    count(data.at("cached").at(i))<=count(row.at(1)),"changed serving request");
            for(auto key:{0,1,2,5,6,7,8})
                require(row.at(key)==ref.at(key),"changed serving response");
        }
        run["rows"]=rows;
        run["cached"]=data.at("cached");
    }
    require(seen.size()==snapshots.size(),"orphan serving snapshot");
    for(const auto& entry:seen)require(entry.second.size()==3,"all three API series required");
    return history;
}

List current(List list, const Json& evidence) {
    // Rebuild the comparison table before selecting any API runs. This also
    // validates workloads, order, row schema, lengths and timing intervals.
    const auto report = ahead_report(evidence);
    const auto& pairs = evidence.at("comparisons");
    const auto& runs = evidence.at("runs");
    const auto& summaries = report.at("comparisons");
    require(pairs.size()==summaries.size(), "incomplete comparisons");
    std::map<Text, std::set<Text>> seen;
    for (size_t i=0; i<pairs.size(); ++i) {
        const auto& pair=pairs.at(i);
        if (str(pair.at("stage"))!="api") continue;
        require(pair.at("before").size()==1 && pair.at("after").size()==1, "one API run per suite");
        const auto& pilot=runs.at(str(pair.at("before").front()));
        const auto& live=runs.at(str(pair.at("after").front()));
        const auto id=str(live.at("model")), key=str(live.at("profile")), suite=str(live.at("suite"));
        auto it=std::find_if(list.begin(),list.end(),[&](const auto& m){return m.id==id;});
        require(it!=list.end() && id!=deep && str(pilot.at("profile"))==key &&
                (it->profile.empty() || it->profile==key) && !key.empty() &&
                key.size()<=40 && key.find_first_not_of("abcdefghijklmnopqrstuvwxyz0123456789-")==Text::npos,
                "inconsistent API profile");
        require(one_of(suite,{"speed","smoke","quality"}) && seen[id].insert(suite).second,
                "duplicate or unexpected API run");
        it->profile=key;
        const auto& summary=summaries.at(i);
        const auto& answers=live.at("rows");
        if (suite=="speed") {
            require(count(summary.at("matched"))==answers.size(), "changed API responses");
            it->pair.samples.clear();
            auto order=ordered_tasks(id==muse);
            require(order.size()==answers.size(), "incomplete deployed benchmark");
            for (size_t j=0;j<answers.size();++j) {
                const auto& row=answers.at(j);
                const auto t=real(row.at(3)), end=real(row.at(4));
                require(order.at(j)==str(row.at(0)) && count(row.at(2))==320 &&
                        str(row.at(5))=="length" && end>t, "unexpected API sample");
                auto& s=it->pair.samples.emplace_back(Json{
                    {"task",row.at(0)}, {"tokens",320}, {"first",t}, {"last",end},
                    {"rate",319.0/(end-t)}, {"same",true}});
                s.check(320);
            }
        } else {
            for (size_t j=0;j<answers.size();++j)
                require(answers.at(j).at(7)==pilot.at("rows").at(j).at(7), "changed API verdict");
            if (suite=="quality") {
                const auto& values=summary.at("candidate").at("passed");
                it->checks=std::make_pair(count(values.at(0)),count(values.at(1)));
            }
        }
    }
    for (const auto& model:seen)
        require(model.second.size()==3,"publish speed, tool and quality checks together");
    std::stable_sort(list.begin(),list.end(),[](const auto& a,const auto& b){
        return a.pair.central()>b.pair.central();
    });
    return list;
}
}  // namespace st::pages
