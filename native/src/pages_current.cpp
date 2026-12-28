// SPDX-License-Identifier: MIT
// Only promote a complete set of serving checks from one named profile.
// The earlier single-host measurements and the original API report stay intact.
#include "ahead_report.hpp"
#include "pages.hpp"
#include <map>
#include <set>

namespace st::pages {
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
        it->link="experiments/read-ahead/";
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
