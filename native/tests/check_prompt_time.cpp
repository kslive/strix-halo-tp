// SPDX-License-Identifier: MIT
#include "prompt_partition.hpp"
#include "settings.hpp"
#include "../../experiments/prompt-partition/row_interval.hpp"
using namespace st;
int main() {
    return command([] {
        const auto folder=root()/"experiments/prompt-partition";
        const auto main=json(folder/"results/glm.json"),depth=json(folder/"depth/glm.json");
        auto sampling=json(folder/"sampling/glm.json");
        auto long_runs=json(folder/"tails/glm.json");
        constexpr unsigned gate=strix_interval::threshold;
        for(bool ru:{false,true}){
            const auto checked=partition::compare(main,depth,gate);
            partition::validate(checked);
            require(checked.at("main").n==56 && checked.at("all").n==63,"missing cases");
            const auto& group=checked.at("split");
            const auto& rest=checked.at("rest");
            require(group.n+rest.n==56 && rest.passed+group.passed==checked.at("main").passed,
                    "invalid partition");
            size_t n=0;
            for(const auto& run:main.at("runs")){
                for(const auto& item:run.at("samples")){
                    auto tail=(count(item.at("prompt"))-2)%4096;
                    if(strix_interval::irregular(static_cast<int>(tail)))++n;
                }
            }
            require(n==group.n,"different eligibility rule");
            require(!partition::tail_table(depth,long_runs,ru).empty(),"long request checks");
            const auto sdk=paired_settings::verify(sampling);
            require(sdk.id=="glm" && sdk.at("all").n==52,"wrong model in sampling data");
            require(!paired_settings::summary({sdk},ru).empty(),"missing samples");
            require(!partition::table(checked,ru).empty(),"no timing report");
            for(bool phone:{false,true})
                require(partition::chart(checked,ru,phone).find("</svg>")!=Text::npos,"missing chart");
        }
        auto reject=[&](auto change){
            auto broken=main;
            change(broken);
            rejects([&]{(void)partition::compare(broken,depth,gate);});
        };
        reject([](auto& v){v.at("runs")[0]["samples"][1]["patch"]["prefill_ms"]=0;});
        reject([](auto& v){v.at("runs")[1]["samples"][3]["base"]["cached"]=1;});
        reject([](auto& v){v.at("runs")[1]["samples"][3]["base"]["sha256"]=Text(64,'a');});
        reject([](auto& v){v.at("runs")[1]["samples"][0]["prompt"]=1;});
        reject([](auto& v){v.at("runs")[1]["samples"][0]["prompt"]=0;});
        reject([](auto& v){v.at("runs")[1]["samples"].erase(0);});
        reject([](auto& v){v.at("runs")[0]["samples"][0]["patch"]["first"]=1e6;});
        auto altered=depth;
        altered.at("runs")[0]["seed"]=42;
        rejects([&]{(void)partition::compare(main,altered,gate);});
        rejects([&]{(void)partition::compare(main,depth,1);});
        auto tails=long_runs;
        tails.at("runs")[1]["samples"][1]["request"]=Text(64,'a');
        rejects([&]{(void)partition::tail_table(depth,tails,false);});
        tails=long_runs;
        tails.at("runs")[0]["samples"][0]["base"]["prefill_ms"]=311;
        rejects([&]{(void)partition::tail_table(depth,tails,false);});
        tails=long_runs;
        tails.at("runs")[1]["samples"][2]["prompt"]=99;
        rejects([&]{(void)partition::tail_table(depth,tails,false);});
        auto regression=partition::compare(main,depth,gate);
        regression.rows["all"].patch=regression.at("all").base;
        rejects([&]{partition::validate(regression);});
        sampling.at("runs")[1]["samples"][2]["patch"]["reason"]=Text(64,'b');
        rejects([&]{(void)paired_settings::verify(sampling);});
    });
}
