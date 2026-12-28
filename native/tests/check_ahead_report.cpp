// SPDX-License-Identifier: MIT
#include "ahead_report.hpp"
using namespace st;

int main(){return command([]{
    const auto dir=root()/"experiments/read-ahead";
    const auto runs=json(dir/"runs.json");
    const auto summary=ahead_report(runs);
    require(count(summary.at("runs"))==runs.at("runs").size(),"run count");
    require(summary==json(dir/"summary.json"),"stale read-ahead summary");
    require(ahead_table(summary).find("Matched")!=Text::npos &&
            ahead_table(summary,true).find("Совпало")!=Text::npos,"missing headings");
    // A cold pair of ten-request passes and a warmed twenty-request run
    // have the same size, but belong to different configurations of the test.
    {
        bool combined=false,warmed=false;
        for(size_t i=0;i<runs.at("comparisons").size();++i){
            const auto& row=summary.at("comparisons").at(i);
            if(str(row.at("model"))!="qwen38-flash-next-q4" || str(row.at("from"))!="base" ||
               str(row.at("to"))!="width-fixed" || str(row.at("suite"))!="short" || count(row.at("n"))!=20)
                continue;
            const auto& pair=runs.at("comparisons").at(i);
            const auto stage=str(pair.at("stage"));
            if(stage!="verify" && stage!="combine")continue;
            const auto& prev=pair.at("before");const auto& next=pair.at("after");
            const auto ref=str(prev.front());
            if(stage=="verify"){
                require(prev.size()==1 && str(runs.at("runs").at(ref).at("suite"))=="speed",
                        "expected one warm speed run");
                warmed=true;
            }else{
                require(prev.size()==2 && next.size()==2,"expected both prompt orders");
                auto swapped=runs;
                auto& item=swapped.at("comparisons").at(i);
                for(const auto side:{"before","after"})std::swap(item.at(side).at(0),item.at(side).at(1));
                rejects([&]{ahead_report(swapped);});
                combined=true;
            }
        }
        require(combined&&warmed,"keep both Q4 control sets");
    }
    // Equal totals do not guarantee that the same tasks passed.
    bool tested=false;
    for(const auto& pair:runs.at("comparisons")){
        auto x=str(pair.at("before").front()), y=str(pair.at("after").front());
        const auto& source=runs.at("runs").at(x);
        if(str(source.at("suite"))!="quality"||pair.at("before").size()!=1)continue;
        Json grades=runs;
        grades["comparisons"]=Json::array({pair});
        grades["runs"]={{x,source},{y,runs.at("runs").at(y)}};
        auto& copy=grades.at("runs").at(y).at("rows");
        copy=source.at("rows");
        auto different=std::find_if(copy.begin(),copy.end(),[&](const Json& t){
            return t.at(7)!=copy.front().at(7);
        });
        if(different==copy.end())continue;
        std::swap(copy.front().at(7),different->at(7));
        const auto row=ahead_report(grades).at("comparisons").front();
        require(row.at("control").at("passed")==row.at("candidate").at("passed") &&
                count(row.at("matched"))==48 && count(row.at("same_verdict"))==46,
                "mistook equal totals for equal task decisions");
        tested=true;
        break;
    }
    require(tested,"missing graded controls");
    auto first=runs.at("comparisons").front();
    auto a=str(first.at("before").front()),b=str(first.at("after").front());
    Json minimal=runs;
    minimal["runs"]={{a,runs.at("runs").at(a)},{b,runs.at("runs").at(b)}};
    minimal["comparisons"]=Json::array({first});
    const auto base=ahead_report(minimal);
    auto wrong_suite=minimal;
    wrong_suite["comparisons"][0]["stage"]="reload";
    rejects([&]{ahead_report(wrong_suite);});
    wrong_suite["comparisons"][0]["stage"]="combine";
    rejects([&]{ahead_report(wrong_suite);});
    {
        auto check=minimal;
        const Text ref="a3b-base-speed-1",test="a3b-line8-speed-1";
        check["runs"]={{ref,runs.at("runs").at(ref)},{test,runs.at("runs").at(test)}};
        auto& comparison=check["comparisons"][0];
        comparison={{"stage","reload"},{"before",Json::array({ref})},{"after",Json::array({test})}};
        const auto report=ahead_report(check);
        require(report.at("responses")==40&&report.at("comparisons").at(0).at("n")==20,"speed session pair");
        std::swap(comparison["before"],comparison["after"]);
        rejects([&]{ahead_report(check);});
    }
    auto cached=minimal;
    auto& run=cached.at("runs").at(b);
    run["cached"]=Json::array();
    rejects([&]{ahead_report(cached);});
    for (const auto& x:run.at("rows")) run.at("cached").push_back(x.at(1));
    const auto counts=ahead_report(cached).at("comparisons").at(0).at("candidate").at("cache");
    require(count(counts.at("full"))==run.at("rows").size(),"prefix cache accounting");
    run.at("cached").at(0)=999999;
    rejects([&]{ahead_report(cached);});
    auto corrupt=[&](auto change){
        auto bad=minimal;
        change(bad.at("runs").at(b).at("rows"));
        rejects([&]{ahead_report(bad);});
    };
    corrupt([](Json& rows){rows.erase(rows.begin());});
    corrupt([](Json& rows){rows.front().at(0)="warm";});
    corrupt([](Json& rows){rows.front().at(1)=999999;});
    corrupt([](Json& rows){rows.front().at(2)=319;});
    corrupt([](Json& rows){rows.front().at(3)=-1.0;});
    corrupt([](Json& rows){rows.front().at(4)=rows.front().at(3);});
    corrupt([](Json& rows){rows.front().at(5)="stop";});
    corrupt([](Json& rows){rows.front().at(6)="broken";});
    corrupt([](Json& rows){rows.front().at(7)=true;});
    corrupt([](Json& rows){rows.front().at(8)=1;});
    auto bad=minimal;
    bad["comparisons"].front()["after"]=first.at("before");
    rejects([&]{ahead_report(bad);});
    // A changed visible answer must be counted even at the same speed.
    auto& edited=minimal["runs"].at(b)["rows"].front();
    edited[6]=Text(64,'0');
    auto altered=ahead_report(minimal);
    auto& original=base.at("comparisons").front();
    require(count(original.at("prompts"))==10 && original.at("omit_one_prompt_pct").size()==2,"prompt coverage");
    require(real(original.at("omit_one_prompt_pct").front())<=real(original.at("omit_one_prompt_pct").back()),
            "invalid sensitivity range");
    auto& measured=altered.at("comparisons").front();
    require(real(original.at("delta_pct"))==real(measured.at("delta_pct")) &&
            count(original.at("matched"))==1+count(measured.at("matched")),"independent digest check");
});}
