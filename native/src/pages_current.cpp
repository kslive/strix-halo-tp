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
