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
        for(auto key:{"STRIX_DSPARK_MID","STRIX_DSPARK_VOCAB","STRIX_DSPARK_BOOKS","STRIX_DSPARK_BATCH","STRIX_DSPARK_MASS","STRIX_DSPARK_DRAW","STRIX_DSPARK_SPLIT","STRIX_DSPARK_AHEAD","STRIX_DSPARK_OVERLAP","STRIX_DSPARK_EXPERT","STRIX_DSPARK_DENSE","STRIX_STAGE_CYCLES","STRIX_DSPARK_WIDTH","STRIX_TP_DUAL_JOIN","GUFO_MS_TP_PIN","GUFO_MS_TP_FAST_JOIN"})
            require(!start.vars.contains(key),"default trial variable");
        for(auto opt:{"--ds-batch","--ds-mass","--ds-books","--ds-vocab","--ds-mid","--ds-split-ahead"}){
            const auto group=View(opt)=="--ds-batch";
            const auto books=View(opt)=="--ds-books";
            const auto mid=View(opt)=="--ds-mid";
            const auto combined=View(opt)=="--ds-split-ahead";
            const auto vocab=View(opt)=="--ds-vocab";
            const auto key=combined?"STRIX_DSPARK_SPLIT":mid?"STRIX_DSPARK_MID":group?"STRIX_DSPARK_BATCH":books?"STRIX_DSPARK_BOOKS":vocab?"STRIX_DSPARK_VOCAB":"STRIX_DSPARK_MASS";
            const int last=mid?5:(group||vocab||combined)?4:books?3:7;
            for(int i=0;i<=last;++i){
                auto n=std::to_string(i);
                auto p=config(deep,role,{"--ds-ahead","4",opt,n,"--ds-width","2"},pair);
                require(p.vars.at(key)==n&&p.vars.at("STRIX_DSPARK_WIDTH")=="2"&&
                        p.vars.at("STRIX_DSPARK_AHEAD")=="4","sampler settings");
            }
            rejects([&]{config(q4,role,{opt,"1"},pair);});
            for(auto bad:{std::to_string(last+1),Text("-1"),Text("01"),Text("x")}){
                rejects([&]{config(deep,role,{"--ds-ahead","4",opt,bad,"--ds-width","2"},pair);});
            }
            for(auto opts:{Words{opt,"1"},Words{opt,"1","--ds-ahead","4"},
                           Words{opt,"1","--ds-ahead","2","--ds-width","2"},
                           Words{opt,"1","--ds-overlap","4","--ds-width","2"},
                           Words{opt,"1","--ds-ahead","4","--ds-width","0"},
                           Words{"--ds-split-ahead","1","--ds-mid","1","--ds-ahead","4","--ds-width","2"},
            Words{"--ds-mid","0","--ds-vocab","1","--ds-ahead","4","--ds-width","2"},
            Words{"--ds-vocab","1","--ds-books","0","--ds-ahead","4","--ds-width","2"},
            Words{"--ds-vocab","0","--ds-mass","1","--ds-ahead","4","--ds-width","2"},
            Words{"--ds-books","0","--ds-batch","0","--ds-ahead","4","--ds-width","2"},
                           Words{"--ds-books","1","--ds-mass","2","--ds-ahead","4","--ds-width","2"},
                           Words{"--ds-batch","0","--ds-mass","0","--ds-ahead","4","--ds-width","2"}})
                rejects([&]{config(deep,role,opts,pair);});
        }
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
        for(auto key:{"--ds-ahead","--ds-overlap"}){
            auto envkey=View(key)=="--ds-ahead"?"STRIX_DSPARK_AHEAD":"STRIX_DSPARK_OVERLAP";
            for(int i=0;i<10;++i){
                auto n=std::to_string(i);
                auto p=config(deep,role,{key,n,"--ds-width","2"},pair);
                require(p.vars.at(envkey)==n&&p.vars.at("STRIX_DSPARK_WIDTH")=="2","read policy");
                require(p.vars.contains("STRIX_DSPARK_AHEAD")!=p.vars.contains("STRIX_DSPARK_OVERLAP"),"multiple overlays");
            }
            for(auto options:{Words{key,"10"},Words{key,"01"},Words{key,"-1"},Words{key,"x"},
                              Words{key,"1","--ds-dense","0"},Words{key,"0","--ds-experts","2"},
                              Words{key,"0","--ds-join","fast"},Words{key,"1","--ds-profile"},
                              Words{key,"0","--no-draft"},Words{key,"2",key,"3"},
                              Words{"--ds-overlap","1","--ds-ahead","1"}})
                rejects([&]{config(deep,role,options,pair);});
            rejects([&]{config(q4,role,{key,"0"},pair);});
        }
        for(int i=0;i<5;++i){
            auto n=std::to_string(i);
            auto p=config(deep,role,{"--ds-split",n,"--ds-width","2"},pair);
            require(p.vars.at("STRIX_DSPARK_SPLIT")==n&&p.vars.at("STRIX_DSPARK_WIDTH")=="2","split policy");
        }
        rejects([&]{config(q4,role,{"--ds-split","1"},pair);});
        for(const auto& n:{"0","1","2"}){
            auto p=config(deep,role,{"--ds-draw",n,"--ds-width","2"},pair);
            require(p.vars.at("STRIX_DSPARK_DRAW")==n&&p.vars.at("STRIX_DSPARK_WIDTH")=="2","draw policy");
        }
        rejects([&]{config(q4,role,{"--ds-draw","1"},pair);});
        for(auto options:{Words{"--ds-draw","3"},Words{"--ds-draw","-1"},Words{"--ds-draw","01"},
                          Words{"--ds-draw","1","--ds-overlap","0"},Words{"--ds-draw","2","--no-draft"},
                          Words{"--ds-draw","0","--ds-split","1"},Words{"--ds-draw","1","--ds-join","off"}})
            rejects([&]{config(deep,role,options,pair);});
        for(auto options:{Words{"--ds-split","5"},Words{"--ds-split","-1"},Words{"--ds-split","11"},
                          Words{"--ds-split","1","--ds-ahead","2"},Words{"--ds-split","0","--ds-overlap","0"},
                          Words{"--ds-split","2","--no-draft"},Words{"--ds-split","2","--ds-dense","0"},
                          Words{"--ds-dense","3"},Words{"--ds-experts","-1"},Words{"--ds-width","6"},Words{"--ds-width","2","--no-draft"},
                          Words{"--ds-profile","--no-draft"},Words{"--ds-join","any"},
                          Words{"--ds-width","1","--ds-width","2"}})
            rejects([&]{config(deep,role,options,pair);});
        for(auto options:{Words{"--ds-experts","1"},Words{"--ds-dense","0"},Words{"--ds-width","1"},Words{"--ds-join","fast"},Words{"--ds-profile"}})
            rejects([&]{config(q4,role,options,pair);});
    }
});}
