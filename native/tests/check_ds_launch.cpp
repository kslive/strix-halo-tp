#include "launch.hpp"
using namespace st;
namespace {
Launch config(View model,View role,Words opts,bool pair=true){
    Words flags{Text(model),Text(role),"--root","/weights","--rail","mock0"};
    flags.insert(flags.end(),opts.begin(),opts.end());
    return Launch(std::move(flags),pair);
}
}
int main(){return command([]{
    for(bool pair:{false,true})for(auto role:{"rank0","rank1"}){
        auto start=config(deep,role,{},pair);
        for(auto key:{"STRIX_DSPARK_EXPERT","STRIX_DSPARK_DENSE","STRIX_STAGE_CYCLES","STRIX_DSPARK_WIDTH","STRIX_TP_DUAL_JOIN","GUFO_MS_TP_PIN","GUFO_MS_TP_FAST_JOIN"})
            require(!start.vars.contains(key),"default trial variable");
        for(auto choice:{"off","dual","fast","both","pin","all"}){
            auto p=config(deep,role,{"--ds-join",choice},pair);
            require(p.vars.contains("STRIX_TP_DUAL_JOIN")==one_of(choice,{"dual","both","all"}),"wrong join");
            require(p.vars.contains("GUFO_MS_TP_PIN")==one_of(choice,{"pin","all"}),"wrong pin");
            require(p.vars.contains("GUFO_MS_TP_FAST_JOIN")==one_of(choice,{"fast","both","all"}),"wrong fast mode");
        }
        for(auto n:{"0","1","2","3","4","5"}){
            auto p=config(deep,role,{"--ds-width",n,"--ds-profile"},pair);
            require(p.vars.at("STRIX_DSPARK_WIDTH")==n&&p.vars.at("STRIX_STAGE_CYCLES")=="1","missing toggles");
            require(p.vars.at("STRIX_READ_SLICE")=="1","loader changed");
        }
        for(auto a:{"0","1","2"})for(auto b:{"0","1","2"}){
            auto p=config(deep,role,{"--ds-dense",a,"--ds-experts",b},pair);
            require(p.vars.at("STRIX_DSPARK_DENSE")==a && p.vars.at("STRIX_DSPARK_EXPERT")==b,"kernel options");
        }
        for(auto options:{Words{"--ds-dense","3"},Words{"--ds-experts","-1"},Words{"--ds-width","6"},Words{"--ds-width","2","--no-draft"},
                          Words{"--ds-profile","--no-draft"},Words{"--ds-join","any"},
                          Words{"--ds-width","1","--ds-width","2"}})
            rejects([&]{config(deep,role,options,pair);});
        for(auto options:{Words{"--ds-experts","1"},Words{"--ds-dense","0"},Words{"--ds-width","1"},Words{"--ds-join","fast"},Words{"--ds-profile"}})
            rejects([&]{config(q4,role,options,pair);});
    }
});}
