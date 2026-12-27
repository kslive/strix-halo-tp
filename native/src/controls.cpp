#include "readers.hpp"
#include "bench.hpp"
#include "pages.hpp"
#include "weights.hpp"
namespace st {
Text controls_table(const Json& data,bool ru) {
    using pages::tr;
    using pages::fmt;
    Suite suite;
    std::ostringstream s;
    s<<tr(ru,"| Model | Build | tok/s | vs stock | Wins | Smoke | Direct | Thinking | Same |",
             "| Модель | Сборка | ток/с | К штатной | Побед | Проверки | Сразу | Рассуждение | Совпало |")
     <<"\n| :-- | :-- | --: | --: | --: | --: | --: | --: | --: |\n";
    require(data.is_object()&&data.size()==2,"expected two control models");
    for(auto model:{q4,uncensored}){
        const auto& group=data.at(Text(model));
        require(group.is_object()&&group.size()==3,"expected three builds per model");
        const auto& stock=group.at("stock");
        double reference=0;
        for(auto mode:{"stock","0","4"}){
            const auto& run=group.at(mode);
            require(run.is_object()&&run.size()==3,"invalid control run");
            const bool baseline=View(mode)=="stock";
            size_t wins=0,same=0,smoke=0,direct=0,thinking=0;
            double seconds=0;
            for(auto name:{"speed","smoke","quality"}){
                const bool speed=View(name)=="speed",quick=View(name)=="smoke";
                const auto& rows=run.at(name);
                auto plan=suite.plan("trial","qwen",name,0);
                require(rows.is_array()&&rows.size()+1==plan.size()&&rows.size()==(speed?20:quick?4:48),
                        "missing controls or warm-up included");
                for(size_t i=0;i<rows.size();++i){
                    const auto& row=rows.at(i);
                    const auto& other=stock.at(name).at(i);
                    const auto& query=plan.at(i+1);
                    require(row.is_object()&&row.size()==(speed?6:5)&&row.at("task")==query.at("task")&&
                            row.at("equal").is_boolean(),"unexpected task or verdict");
                    const auto limit=count(query.at("body").at("max_tokens"));
                    const auto n=count(row.at("tokens"));
                    const auto why=str(row.at("finish"));
                    require(n>0&&n<=limit&&((why=="length"&&n==limit)||why=="stop"||
                            (why=="tool_calls"&&row.at("task")=="tool")),"invalid stop or length");
                    const bool equal=row.at("equal").get<bool>();
                    require(!baseline||equal,"stock compared to itself");
                    if(equal){
                        require(row.at("tokens")==other.at("tokens")&&row.at("finish")==other.at("finish"),
                                "inconsistent equality record");
                        ++same;
                    }
                    if(speed){
                        require(n==320&&why=="length","short speed run");
                        const auto a=real(row.at("first")),b=real(row.at("last"));
                        require(a>0&&b>a,"invalid answer timing");
                        seconds+=b-a;
                        wins+=b-a<real(other.at("last"))-real(other.at("first"));
                    }else{
                        require(row.at("pass").is_boolean(),"missing grade");
                        bool pass=row.at("pass").get<bool>();
                        require(!pass||why!="length","truncated answer passed");
                        if(equal)require(row.at("pass")==other.at("pass"),"inconsistent grade");
                        if(quick)smoke+=pass;
                        else if(i<24)direct+=pass;
                        else thinking+=pass;
                    }
                }
            }
            const auto rate=20.*319/seconds;
            if(baseline)reference=rate;
            const auto delta=100*(rate/reference-1);
            s<<"| "<<(model==q4?"A3B":"Uncensored")<<" | "
             <<(baseline?tr(ru,"Stock","Штатная"):View(mode))<<" | "<<fmt(rate,ru)<<" | ";
            if(baseline)s<<"— | —";
            else s<<(delta>0?"+":"")<<fmt(delta,ru)<<"% | "<<wins<<"/20";
            s<<" | "<<smoke<<"/4 | "<<direct<<"/24 | "<<thinking<<"/24 | "
             <<(baseline?"—":std::to_string(same)+"/72")<<" |\n";
        }
    }
    return s.str();
}
}
