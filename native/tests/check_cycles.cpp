// SPDX-License-Identifier: MIT
#include "../../experiments/decoding-loops/chart.hpp"
using namespace st::cycle;
int main(){return command([]{
    check();
    const auto location=root()/"experiments/decoding-loops";
    for(auto suite:{"loops","loopmini","loopfix","loopref","loopcarry","loopagain","loopbrief","loopdaily","loopcode"}){
        std::istringstream input(read_file(location/(Text(suite)+".txt")));
        Text name;
        std::set<Text> tasks;
        while(input>>name){
            require(tasks.insert(name).second,"repeated exercise");
            const auto spec=first_request("glm54-pair","glm54",name,703);
            require(spec.at("task")==name && spec.at("body").at("model")=="glm54-pair","plan mismatch");
        }
        require(tasks.contains("G_warm") && tasks.size()>=6,"incomplete exercise set");
    }
    const auto results=location/"results";
    if(!fs::exists(results))return;
    size_t tested=0;
    for(const auto& item:fs::directory_iterator(results)){
        require(item.is_regular_file()&&item.path().extension()==".json","unexpected loop result");
        auto data=json(item.path());
        require(!verify(data).empty(),"empty exercise results");
        const auto series=strip("GLM",data);
        require(series.exercises.size()==data.at("samples").size(),"exercise count drift");
        for(unsigned j=0;j<4;++j){
            unsigned total=0;
            for(const auto& item:series.exercises)total+=item[j];
            require(total==series.count[j],"wrong signal count");
        }
        auto matched=series;
        compare_strip(matched,data,data);
        require(matched.trial==matched.count && !matched.lost && matched.seconds[0]>0 &&
                matched.seconds[0]==matched.seconds[1],"inconsistent elapsed time");
        for(const bool ru:{false,true})for(const bool narrow:{false,true}){
            const auto timing=matrix({matched},ru,narrow);
            require(timing.find("API")!=Text::npos && timing.find(" → ")!=Text::npos &&
                    timing.find(ru?"Потери 0":"Lost 0")!=Text::npos,"missing cycle comparison");
            const auto svg=matrix({series},ru,narrow);
            require(svg.starts_with("<svg ")&&svg.ends_with("</svg>\n")&&
                    svg.find(series.suite)!=Text::npos,"incomplete cycle chart");
        }
        const auto counters=paired_loops(data,data).at("groups").at("all");
        require(series.count[0]==counters.at("valid").at("both")&&
                series.count[1]==counters.at("any_repeat").at("both"),"different chart totals");
        require(counters.at("exercises")==data.at("samples").size() &&
                counters.at("valid").at("only_a").empty() && counters.at("valid").at("only_b").empty() &&
                counters.at("any_repeat").at("only_a").empty() && counters.at("any_repeat").at("only_b").empty(),
                "unexpected differences in a self-comparison");
        auto different=data;
        auto& n=different.at("samples")[0]["turns"][0]["prompt"];
        n=n.get<size_t>()+1;
        (void)verify(different);
        bool paired=false;
        try{(void)paired_loops(data,different);paired=true;}catch(const std::exception&){}
        require(!paired,"accepted different initial prompt token counts");
        ++tested;
        auto invalid=[&](auto change){
            auto altered=data;
            change(altered);
            bool caught=false;
            try{(void)verify(altered);}catch(const std::exception&){caught=true;}
            require(caught,"accepted invalid exercise results");
        };
        invalid([](auto& d){d["alias"]="other";});
        invalid([](auto& d){d["seed"]=0;});
        invalid([](auto& d){d["samples"].erase(0);});
        invalid([](auto& d){d["samples"][0]["tokens"]=0;});
        invalid([](auto& d){d["samples"][0]["turns"][0]["request_hash"]="";});
        invalid([](auto& d){d["samples"][0]["turns"][0]["repeat"][0]=513;});
        invalid([](auto& d){d["samples"][0]["turns"][0]["first"]=-1;});
        invalid([](auto& d){auto& x=d["samples"][0]["reason_repeat"];x=!x.template get<bool>();});
        invalid([](auto& d){d["samples"][0]["turns"][0]["unexpected"]=true;});
    }
    require(tested>0,"missing cycle evidence");
});}
