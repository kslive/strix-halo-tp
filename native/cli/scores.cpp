#include "results.hpp"
using namespace st;
namespace {
Measurements report(View label,const Json& v,u64 n,const Words& tasks){
    auto m=checked(v.at("speed"),tasks,n);
    bool has=std::any_of(m.samples.begin(),m.samples.end(),[](auto& s){return s.same.has_value();});
    std::cout<<std::left<<std::setw(21)<<label<<std::right<<std::setw(8)<<fixed(m.central(),2)
        <<std::setw(8)<<fixed(m.pooled(),2)<<std::setw(8)<<fixed(m.first_ms(),1)<<"  ";
    if(has)std::cout<<std::setw(3)<<m.matches()<<"/"<<m.samples.size();
    else std::cout<<"     —";
    std::cout<<'\n';return m;
}
}
int main(){return command([]{
    std::cout<<"profile                median  pooled  first ms   same\n";
    auto folder=root()/"models/deepseek-v41-flash";
    auto pilot=json(folder/"pilot.json");auto& runs=pilot.at("runs");
    require(runs.is_array()&&runs.size()>=2&&getstr(runs[0],"spec")=="off"&&getstr(runs[1],"spec")=="dspark","unexpected pilot");
    for(size_t i=0;i<runs.size();++i){
        auto& run=runs[i];auto m=report(str(run.at("label")),run,128,{"py_cache","ru_weather"});
        require(count(run.at("context"))==32768&&run.at("match")==Json::array({7,7,7})&&m.matches()==2&&
                std::abs(m.pooled()-real(run.at("pooled")))<.001,"pilot controls");
        std::cout<<"  run "<<i+1<<"  code "<<fixed(m.samples[0].rate,2)<<"    prose "<<fixed(m.samples[1].rate,2)<<'\n';
    }
    auto tasks=ordered_tasks();
    for(bool full:{false,true}){
        auto run=json(folder/(full?"speed-1m.json":"speed.json"));
        require(count(run.at("context"))==(full?1048576:131072)&&getstr(run,"spec")=="dspark"&&
            !run.at("thinking").get<bool>(),"wrong DeepSeek profile");
        auto m=report(full?"DeepSeek 1M":"DeepSeek 131k",run,320,tasks);
        if(full)require(m.matches()==m.samples.size(),"1M output changed");
        auto group=[&](View name,std::initializer_list<View> keys){
            auto part=m.group(keys);
            auto hits=std::count_if(part.samples.begin(),part.samples.end(),[](auto& x){return x.rate>=50;});
            std::cout<<"  "<<std::left<<std::setw(9)<<name<<std::right<<std::setw(8)<<fixed(part.pooled(),3)
                <<" tok/s   "<<std::setw(2)<<hits<<"/"<<part.samples.size()<<" at 50+\n";
        };
        group("code",{"py","ts","rust","go"});group("prose",{"en","ru"});group("English",{"en"});group("Russian",{"ru"});
    }
    auto tests=json(root()/"experiments/rdma-ready/runs.json");
    std::set<std::pair<u64,u64>> expected;
    for(int i=0;i<=6;++i)expected.emplace(i,1);
    for(int i=0;i<=2;++i)expected.emplace(i,2);
    expected.emplace(0,3);
    for(auto& run:tests){
        auto mode=count(run.at("mode")),round=count(run.at("round"));
        require(expected.erase({mode,round})==1,"unexpected or duplicate policy");
        auto m=report("Qwen4 policy "+std::to_string(mode)+" / "+std::to_string(round),run,320,tasks);
        require(m.matches()==tasks.size(),"different response");
        auto& nodes=run.at("sensors");require(nodes.is_array()&&nodes.size()==2,"station count");
        for(auto& node:nodes)require(count(node.at("power_samples")),"missing power samples");
    }
    require(expected.empty(),"missing policy or control");
});}
