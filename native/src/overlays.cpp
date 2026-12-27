// Archived Qwen3.5 trials share the same 10-request screen and 20-request repeat.
#include "lab.hpp"
namespace st::lab {
namespace {
using Choice=std::array<Text,4>;
Choice choice(const Json& r){
    return {getstr(r,"router","f32"),getstr(r,"draft","q4_k_m"),str(r.at("overlay")),str(r.at("scope"))};
}
Text change(double a,double b){return (b>=a?"+":"")+f(gain(a,b))+"%";}
void score_checks(const Json& rows,const Json& base,bool control,std::ostream& out){
    std::array<size_t,3> passed{};
    Words diff;
    for(size_t i=0;i<rows.size();i++){
        auto& row=rows[i];
        require(num(row,"tokens")&&(!control||flag(row,"same"))&&row.at("same").is_boolean(),"bad check metadata");
        auto ok=flag(row,"passed");
        passed[i<7?0:i<31?1:2]+=ok;
        if(ok!=flag(base.at(i),"passed"))diff.push_back((ok?"+":"-")+str(row.at("task")));
    }
    out<<"  controls "<<passed[0]<<"/7   standard "<<passed[1]<<"/24   thinking "<<passed[2]<<"/24"
       <<"   verdict changes "<<(diff.empty()?"none":join(diff,", "))<<'\n';
}
double compare(const Json& run,const Json& base,bool control,const Words& tasks,const Words& tests,std::ostream& out){
    const auto& rows=run.at("speed");
    const auto& ref=base.at("speed");
    const auto& checks=run.at("checks");
    require(labels(checks)==tests,"wrong check order");
    auto data=checked(rows,tasks,320);
    auto original=checked(ref,tasks,320);
    u64 proposed=0,accepted=0,wins=0;
    for(size_t j=0;j<rows.size();j++){
        auto& r=rows.at(j);auto& s=data.samples[j];
        u64 a=num(r,"accepted"),n=num(r,"generated");
        require(s.first>0&&s.last<=number(r,"seconds")&&std::abs(s.rate-319/s.interval())<.002&&
                a<=std::min(n,u64(320))&&n&&n<=960&&s.same.has_value()&&(!control||*s.same),"invalid draft row");
        wins+=s.rate>original.samples[j].rate;
        proposed+=n;accepted+=a;
    }
    out<<"  median "<<f(data.central())<<"  pooled "<<f(data.pooled())<<" ("<<change(original.pooled(),data.pooled())
       <<")  TTFT "<<f(data.first_ms(),1)<<" ms  faster "<<wins<<"/"<<rows.size()
       <<"  match "<<data.matches()<<"/"<<rows.size()<<"  draft "<<accepted<<"/"<<proposed
       <<" ("<<f(100.*accepted/proposed)<<"%)\n";
    if(!tests.empty())score_checks(checks,base.at("checks"),control,out);
    for(size_t j=0;j<rows.size();j++){
        auto& r=rows.at(j);auto& s=data.samples.at(j);
        out<<"  "<<j+1<<"  "<<s.task<<"  "<<f(s.rate)<<"  "<<change(original.samples.at(j).rate,s.rate)
           <<"  accepted "<<num(r,"accepted")<<"/"<<num(r,"generated")<<"  match "<<(*s.same?"yes":"no")<<'\n';
    }
    return data.pooled();
}
void precision(const Json& sizes){
    std::set<Text> names;
    u64 total=0;
    for(auto& row:sizes.at("tensors")){
        require(names.insert(str(row.at("name"))).second,"duplicate matrix family");
        total=add(total,num(row,"bytes"));
        double q5=number(row,"q5_0_rms"),q4=number(row,"q4_0_rms");
        require(0<q5&&q5<q4&&q4<.2,"conversion error");
    }
    require(names.size()==10&&total==8088453120ULL,"tensor count or size");
    std::map<Text,u64> original={{"all",total},{"mixed",4335ULL<<20},{"mixer",3060ULL<<20}};
    std::map<Text,u64> reduction={{"q4_0",16},{"q5_0",12}};
    std::set<std::pair<Text,Text>> formats;
    for(auto& row:sizes.at("overlays")){
        auto scope=str(row.at("scope")),type=str(row.at("type"));
        auto saved=original.at(scope)/34*reduction.at(type);
        require(formats.emplace(type,scope).second&&num(row,"saved")==saved&&
                add(saved,num(row,"bytes"))==num(sizes,"base"),"bad overlay size");
    }
    require(formats.size()==6,"missing overlay formats");
}
}
void overlays(View id,const Json& data,std::ostream& out){
    bool router=id=="q397-router";
    require(keys(data)==Words{"screen","repeat"},"incomplete rounds");
    auto tasks=Suite{}.tasks("qwen","q397",0);
    require(tasks.size()==76,"Qwen suite length");
    for(bool full:{false,true}){
        Text stage=full?"repeat":"screen";
        out<<stage<<'\n';
        auto& runs=data.at(stage);
        length(runs,router?(full?2:4):3);
        require(choice(runs.at(0))==Choice{"f32","q4_k_m","reference","all"},"missing control");
        if(!router)require(labels(runs,"overlay")==Words{"reference","q5_0","q4_0"},"bad overlay order");
        Words order(tasks.begin()+1,tasks.begin()+(full?21:11));
        Words tests(full?tasks.begin()+21:tasks.end(),tasks.end());
        std::map<Choice,double> perf;
        for(auto& run:runs){
            auto key=choice(run);
            auto& [r,d,overlay,scope]=key;
            require(!perf.contains(key)&&one_of(r,{"f32","bf16"})&&one_of(d,{"q4_k_m","q8_0"})&&
                    one_of(overlay,{"reference","q5_0","q4_0"})&&one_of(scope,{"all","mixed","mixer"})&&
                    (scope=="all"||(router&&overlay!="reference"))&&
                    (!router||overlay=="reference"||r=="bf16"||d=="q8_0"),"invalid overlay configuration");
            if(router)out<<r<<"  "<<d<<"  ";
            out<<overlay<<"  "<<scope;
            auto speed=compare(run,runs.at(0),perf.empty(),order,tests,out);
            perf.emplace(key,speed);
        }
        if(router&&!full){
            auto speed=[&](Text r,Text d){return perf.at({r,d,"reference","all"});};
            double a=speed("f32","q4_k_m"),b=speed("f32","q8_0"),c=speed("bf16","q4_k_m"),d=speed("bf16","q8_0");
            out<<"Q8_0 drafter with F32 "<<change(a,b)<<", with BF16 "<<change(c,d)<<'\n'
               <<"BF16 router with Q4_K_M "<<change(a,c)<<", with Q8_0 "<<change(b,d)<<'\n';
        }
    }
    if(!router)precision(read(id,"precision.json"));
}
}
