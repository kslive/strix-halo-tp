// SPDX-License-Identifier: MIT
#include "../../experiments/verified-drafts/compare.hpp"
#include "../../experiments/verified-drafts/compare_svg.hpp"
using namespace st;
int main(){return command([]{
    for(auto preset:{"glm53-flash","deepseek-v41-flash","muse-glimmer-15-30b","qwen38-27b",
                     "qwen4-35b-a3b","qwen4-35b-a3b-uncensored","qwen38-flash-next-q2","qwen38-flash-next-q4"}){
        auto doc=json(root()/"models"/preset/"preset.json");
        require(compare::identify(str(doc.at("alias"))).family==str(doc.at("family")),"unsupported model family");
    }
    const Text name="glm54-pair";
    Suite suite;
    compare::Logs rows;
    constexpr unsigned sets[2]={1501,4931};
    for(size_t run=0;run<4;++run){
        bool reverse=run>1,changed=run==1||run==2;
        for(auto& task:compare::tasks(reverse)){
            auto body=fixed_task(suite,name,"glm",task,sets[reverse]).spec.at("body");
            auto h=sha256(body.dump());
            Json timing={{"prompt_n",37},{"cache_n",3},{"predicted_n",1},{"predicted_ms",changed?25:50},{"prompt_ms",10}};
            rows[run].push_back({{"task",task},{"request_hash",h},{"sha256",h},{"reason_hash",sha256("")},
                           {"prompt",40},{"cached",3},{"tokens",1},{"valid",task!="deliver"},
                           {"calls",0},{"reason_chars",0},{"finish","stop"},{"first",.02},
                           {"seconds",changed?.05:.1},{"server",timing}});
        }
    }
    auto check=[&]{return compare::compare(name,sets[0],sets[1],rows);};
    auto result=check();
    require(result.at("paired")==true&&result.at("all").at("same_response")==56&&
            result.at("all").at("a").at("passed")==54&&result.at("all").at("a").at("cached")==168&&
            std::abs(real(result.at("all").at("decode_change_pct"))-100)<.001&&
            std::abs(real(result.at("bootstrap_95").at("wall_change_pct").at(1))+50)<.001,
            "wrong count, order or speed");
    for(bool ru:{true,false})for(bool small:{true,false}){
        auto image=compare::chart(result,ru,small);
        require(image.starts_with("<svg ")&&image.ends_with("</svg>\n")&&
                image.find(ru?"+100,00%":"+100.00%")!=Text::npos,"missing verified gain");
    }
    const auto pristine=rows[1][1];
    rows[1][1]["reason_hash"]=sha256("different");
    result=check();
    rejects([&]{compare::chart(result,true,true);});
    require(result.at("paired")==false&&!result.contains("bootstrap_95")&&result.at("all").at("same_response")==55,
            "ignored a reasoning change");
    rows[1][1]=pristine;
    rows[1][1]["cached"]=2;rows[1][1]["server"]["cache_n"]=2;rows[1][1]["server"]["prompt_n"]=38;
    result=check();
    require(result.at("paired")==false&&result.at("all").at("same_cache")==55,"ignored cache change");
    rows[1][1]=pristine;
    for(auto key:{"request_hash","sha256","valid","reason_hash","calls","prompt","tokens","cached","finish","first","seconds"}){
        rows[1][1][key]=nullptr;
        rejects([&]{check();});
        rows[1][1]=pristine;
    }
    for(auto key:{"predicted_n","prompt_n","cache_n","predicted_ms","prompt_ms"}){
        rows[1][1]["server"][key]=-1;
        rejects([&]{check();});
        rows[1][1]=pristine;
    }
    rejects([&]{compare::compare(name,1,1,rows);});
    rejects([&]{compare::compare(name,sets[1],sets[0],rows);});
    std::swap(rows[0][2],rows[0][3]);
    rejects([&]{check();});
    std::swap(rows[0][2],rows[0][3]);rows[3].pop_back();
    rejects([&]{check();});
});}
