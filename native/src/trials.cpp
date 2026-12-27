#include "lab.hpp"
namespace st::lab {
namespace {
using Key=std::pair<u64,u64>;
void glm_layouts(const Json& run,u64 mode){
    auto& layouts=run.at("layouts");length(layouts,2);
    require(same_json(layouts[0],layouts[1]),"different rank markers");
    std::set<Key> expected;
    if(mode==1||mode==2)expected.insert({{2048,4096},{4096,4096},{4096,6144}});
    if(mode==1||mode==3)expected.insert({{4096,2048},{8192,2048}});
    require(layouts[0].is_array(),"layout array");
    for(auto& layout:layouts[0]){
        length(layout,4);
        require(count(layout[0])==mode&&expected.erase({count(layout[1]),count(layout[2])})==1,"shape coverage");
        auto n=count(layout[3]);require(n==2||n==3||n==4||n==6,"invalid batch");
    }
    require(expected.empty(),"missing layouts");
}
void calibration(){
    auto doc=read("glm-prefix","calibration.json");
    u64 sum=0;
    for(auto& row:doc.at("steps"))sum=add(sum,count(row.at(1)));
    require(sum==3517,"calibration timings");
    std::vector<u64> totals;
    for(auto& bin:doc.at("bins")){
        u64 n=0;for(auto& v:bin)if(!v.empty())n=add(n,count(v.at(0)));
        totals.push_back(n);
    }
    require(totals==std::vector<u64>{3375,2590,643},"calibration probabilities");
}
void cost(const Json& timing,std::ostream& out){
    std::array<u64,5> totals{};u64 last=0;
    for(auto& step:timing.at("steps")){
        length(step,7);auto width=count(step[0]),n=count(step[1]),kept=count(step[2]);
        require(width>last&&width<=8&&n&&kept>=n&&kept<=mul(n,width),"invalid width or kept tokens");last=width;
        auto total=add(add(count(step[3]),count(step[4])),count(step[5]));
        require(real(step[6])>0&&real(step[6])<=total,"latency out of bounds");
        for(size_t i=0;i<5;++i)totals[i]=add(totals[i],count(step[i+1]));
    }
    auto [steps,kept,draft,verify,finish]=totals;auto tuned=num(timing,"tuned");
    require(tuned>0&&tuned<=steps&&kept>=6300&&kept<=6500,"step counters");
    out<<"    draft "<<f(draft/1e6,3)<<"s    verify "<<f(verify/1e6,3)<<"s    finish "<<f(finish/1e6,3)
       <<"s    steps "<<steps<<"    kept/step "<<f(double(kept)/steps,3)<<"    verifier "<<f(100.*verify/add(draft,add(verify,finish)))<<"%\n";
}
void verdict(const Json& run,const Json& ref,const Suite& suite,bool glm_run,std::ostream& out){
    bool full=run.contains("quality");
    require(full==run.contains("smoke"),"partial quality suite");
    auto warm=keys(run.at("warm"));std::sort(warm.begin(),warm.end());
    require(warm==(full?Words{"quality","smoke","speed"}:Words{"speed"}),"warm flags");
    size_t same=0,total=0,diff=0;
    std::array<size_t,3> passed{};
    for(auto& group:warm){
        same+=flag(run.at("warm"),group);++total;
        auto& rows=run.at(group);
        auto expected=suite.tasks("qwen",group,0);expected.erase(expected.begin());
        require(labels(rows)==expected,"incorrect prompt order in "+group);
        for(size_t i=0;i<rows.size();++i){
            auto& row=rows[i];same+=flag(row,"same");++total;
            if(group!="speed"){
                auto ok=flag(row,"passed");passed[group=="smoke"?0:i<24?1:2]+=ok;
                diff+=ok!=flag(ref.at(group).at(i),"passed");
            }
        }
    }
    if(&run==&ref)require(same==total,"self comparison");
    out<<"    same "<<same<<'/'<<total;
    if(full){
        out<<"    smoke "<<passed[0]<<"/4, direct "<<passed[1]<<"/24, thinking "<<passed[2]<<"/24";
        if(glm_run)out<<"    changed checks "<<diff<<"/52";
    }
    out<<'\n';
}
}
void validate_trials(View id,const Json& trials,std::ostream& out){
    bool prefix=id=="glm-prefix",q6=id=="glm-q6",prefetch=id=="gufo-prefetch",q8=id=="q8-rows";
    require(prefix||q6||prefetch||q8||id=="gufo-cover","unknown trial group");
    if(prefix)calibration();
    std::set<u64> modes;
    if(q8)modes={0,10,11,12};
    else for(unsigned m=0;m<(prefix?6u:q6?4u:7u);++m)modes.insert(m);
    require(trials.is_array()&&!trials.empty(),"missing trial set");
    Suite config;std::set<Key> seen;
    auto& ref=trials.front();
    require(num(ref,"mode")==0&&num(ref,"round")==1,"missing first control");
    std::map<u64,const Json*> controls;
    for(auto& t:trials)if(num(t,"mode")==0)controls.emplace(num(t,"round"),&t);
    for(auto& run:trials){
        auto mode=num(run,"mode"),round=num(run,"round");
        require(modes.contains(mode)&&round>=1&&round<=26&&seen.emplace(mode,round).second&&controls.contains(round),"invalid mode, repeat or baseline");
        auto& base=(prefix||prefetch?ref:*controls.at(round)).at("speed");auto& speed=run.at("speed");
        length(base,20);length(speed,20);
        size_t wins=0;std::vector<double> rates,first,code,prose;
        for(size_t i=0;i<20;++i){
            auto& row=speed[i];Sample s(row);
            require(s.tokens==320&&num(row,"chars")&&s.first>0&&s.interval()>0&&s.last<=number(row,"seconds")&&
                    std::abs(319./s.interval()-s.rate)<.002,"invalid timed sample");
            wins+=s.rate>number(base[i],"rate");rates.push_back(s.rate);first.push_back(s.first);
            auto type=View(s.task).substr(0,s.task.find('_'));
            if(one_of(type,{"py","go","ts","rust"}))code.push_back(s.rate);
            else if(one_of(type,{"en","ru"}))prose.push_back(s.rate);
        }
        require(code.size()==8&&prose.size()==12,"unexpected task split");
        out<<"mode "<<mode<<", run "<<round<<"    median "<<f(median(rates))<<"    pooled "<<f(harmonic(rates))
           <<"    first "<<f(1000*median(first),1)<<" ms    wins "<<wins<<"/20";
        verdict(run,ref,config,q6||prefix,out);
        if(q6)glm_layouts(run,mode);
        if(prefix||q6)cost(run.at("timing"),out);
        out<<"    code "<<f(harmonic(code))<<"    prose "<<f(harmonic(prose))<<"    max "<<f(*std::max_element(rates.begin(),rates.end()))<<'\n';
    }
    for(auto m:modes)require(seen.contains({m,1}),"incomplete sweep");
    if(!prefetch)paired(trials,out);
    if(!prefetch&&!prefix)telemetry(trials,out);
}
void width(){
    auto doc=guide("gufo-width");auto runs=read("gufo-width");
    for(auto& [slug,variant]:Env{{Text(q4),"Standard"},{Text(uncensored),"Uncensored"},{Text(uncensored)+"-repeat","Repeat"}}){
        auto& variants=runs.at(slug);bool repeat=variant=="Repeat";
        require(variants.size()==(repeat?2:3),"width policy count");
        for(auto& [key,mode]:Env{{"wr","Reference"},{"v100","100"},{"v180","180"}}){
            if(repeat&&key=="v180")continue;
            auto& trial=variants.at(key);auto& rows=trial.at("samples");
            require(labels(rows)==ordered_tasks(),"incorrect width tasks");
            for(auto& row:rows){
                Sample s(row);
                require(s.tokens==320&&num(row,"n")==320&&getstr(row,"finish")=="length"&&num(row,"chars")&&!num(row,"reason_chars")
                        &&s.interval()>0&&std::abs(319./s.interval()-s.rate)<.02,"bad width sample");
            }
            auto rates=field(rows);
            auto text="| "+variant+" | "+mode+" | "+f(median(rates))+" | "+f(harmonic(rates))+" | "+
                std::to_string(checks(trial.at("standard")))+" | "+std::to_string(checks(trial.at("thinking")))+" |";
            has(doc,text);std::cout<<text<<'\n';
        }
    }
    auto& rep=runs.at(Text(uncensored)+"-repeat");auto& a=rep.at("wr");auto& b=rep.at("v100");
    for(auto key:{"standard","thinking"})require(same_json(a.at(key),b.at(key)),"quality changed in repeat");
    auto x=field(a.at("samples")),y=field(b.at("samples"));int wins=0;
    for(size_t i=0;i<x.size();++i)wins+=y[i]>x[i];
    require(wins==12&&f(gain(median(x),median(y)))=="0.13"&&f(gain(harmonic(x),harmonic(y)))=="0.12","unexpected repeat");
    has(doc,"0.13%");has(doc,"0.12%");
}
}
