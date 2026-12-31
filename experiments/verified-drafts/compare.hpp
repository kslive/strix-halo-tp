// SPDX-License-Identifier: MIT
#pragma once
#include "../block-schedule/sampling.hpp"
#include "schedule.hpp"
#include "settings.hpp"

// Compare raw draft-probe or paired-probe receipts. This client makes no network requests.
// Any text fields in a provider's response stay outside the summary.
namespace st::compare {
struct Model { View family,name; };
inline Model identify(View alias) {
    if(alias=="glm54-pair")return {"glm","GLM-5.4"};
    if(alias=="glm-pair"||alias=="glm53-flash")return {"glm","GLM-5.3 Flash"};
    if(alias=="deepseek41-q2-pair"||alias=="deepseek-v41-flash")return {"deepseek","DeepSeek V4.1 Flash"};
    if(alias=="glimmer-pair"||alias=="muse-glimmer-15-30b")return {"muse","Muse Glimmer 1.5 30B"};
    if(alias=="qwen-27b-pair"||alias=="qwen38-27b")return {"qwen","Qwen3.8 27B"};
    if(alias=="qwen4-gufo-pair"||alias=="qwen4-35b-a3b")return {"qwen","Qwen4 35B A3B"};
    if(alias=="qwen4-uncensored-pair"||alias=="qwen4-35b-a3b-uncensored")return {"qwen","Qwen4 35B Uncensored"};
    if(alias=="qwen-fast-pair"||alias=="qwen38-flash-next-q2")return {"qwen","Qwen3.8 Flash Next Q2"};
    if(alias=="qwen-quality-pair"||alias=="qwen38-flash-next-q4")return {"qwen","Qwen3.8 Flash Next Q4"};
    fail("unknown test model");
}
inline Words tasks(bool reversed,bool sampling=false){
    if(sampling){
        const auto folder=root()/"experiments/block-schedule";
        std::istringstream s(read_file(folder/(reversed?"sdkback.txt":"sdk.txt")));
        Words rows;
        std::map<char,unsigned> modes;
        for(Text name;s>>name;){
            require(name.size()>2 && name[1]=='_', "missing sampling code");
            if(!rows.empty())++modes[name[0]];
            rows.push_back(name);
        }
        const std::map<char,unsigned> expected={{'D',16},{'L',3},{'H',3},{'R',2},{'T',2}};
        require(rows.size()==27 && rows.front()=="T_warm" && modes==expected &&
                std::set<Text>(rows.begin(),rows.end()).size()==27,"unexpected sampling schedule");
        return rows;
    }
    const auto folder=root()/"experiments/verified-drafts";
    std::istringstream s(read_file(folder/(reversed?"mirror.txt":"study.txt")));
    Words rows;
    for(Text name;s>>name;)rows.push_back(name);
    require(rows.size()==29&&rows.front()=="warm"&&std::set<Text>(rows.begin(),rows.end()).size()==29,
            "expected one warm-up and 28 distinct requests");
    return rows;
}
struct Record {
    u64 tokens{},prompt{},cached{},calls{},notes{};
    double seconds{},first{},generation{},prefill{};
    bool ok{};
    Text text,reason,finish;
    bool same(const Record& b)const{
        return tokens==b.tokens&&calls==b.calls&&notes==b.notes&&text==b.text&&
               reason==b.reason&&finish==b.finish&&ok==b.ok;
    }
};
inline Record read(const Json& r,View name,View request,u64 limit){
    const auto& t=r.at("server");
    require(r.at("task")==name&&r.at("request_hash")==request,"request differs for "+Text(name));
    Record v;
    v.tokens=count(r.at("tokens"));v.prompt=count(r.at("prompt"));v.cached=count(r.at("cached"));
    v.calls=count(r.at("calls"));v.notes=count(r.at("reason_chars"));
    v.seconds=real(r.at("seconds"));v.first=real(r.at("first"));
    v.generation=real(t.at("predicted_ms"))/1000;v.prefill=real(t.at("prompt_ms"))/1000;
    v.ok=r.at("valid").get<bool>();
    v.text=str(r.at("sha256"));v.reason=str(r.at("reason_hash"));v.finish=str(r.at("finish"));
    auto digest=[](View s){return s.size()==64&&s.find_first_not_of("0123456789abcdef")==View::npos;};
    require(digest(v.text)&&digest(v.reason)&&one_of(v.finish,{"length","tool_calls","stop"})&&
            v.calls<=v.tokens&&v.notes<(1ULL<<30),"invalid response metadata");
    require(v.prompt&&v.tokens&&v.tokens<=limit&&count(t.at("predicted_n"))==v.tokens&&
            v.cached==count(t.at("cache_n"))&&v.prompt==add(v.cached,count(t.at("prompt_n"))),
            "token accounting differs for "+Text(name));
    require(v.generation>0&&v.prefill>=0&&v.first>0&&v.first<=v.seconds&&
            v.generation+v.prefill<=v.seconds+0.005&&v.seconds<86400,"invalid server timing");
    return v;
}
struct ClockSum {
    u64 tokens{},processed{},cached{},passed{};
    double wall{},first{},generation{},prefill{};
    std::vector<double> ttf;
    void push(const Record& r){
        tokens=add(tokens,r.tokens);cached=add(cached,r.cached);
        processed=add(processed,r.prompt-r.cached);passed+=r.ok;
        ttf.push_back(r.first);
        wall+=r.seconds;first+=r.first;generation+=r.generation;prefill+=r.prefill;
    }
    double rate()const{return double(tokens)/generation;}
    Json report(size_t n)const{
        require(ttf.size()==n&&n>0,"invalid time-to-first-token sample");
        auto seq=ttf;
        std::sort(seq.begin(),seq.end());
        const auto median=(seq[(n-1)/2]+seq[n/2])/2;
        return {{"median_first_s",median},{"passed",passed},{"tokens",tokens},{"processed",processed},{"cached",cached},
                {"wall_s",wall},{"generation_s",generation},{"prefill_s",prefill},
                {"mean_first_s",first/n},{"decode_tps",rate()}};
    }
};
struct Paired {
    ClockSum a,b;
    size_t count{},same{},cache{},wins{},lost{},fixed{};
    void push(const Record& x,const Record& y){
        a.push(x);b.push(y);++count;
        same+=x.same(y);cache+=x.cached==y.cached;
        wins+=x.seconds>y.seconds;lost+=x.ok&&!y.ok;fixed+=!x.ok&&y.ok;
    }
    double decode_pct()const{return 100*(b.rate()/a.rate()-1);}
    double wall_pct()const{return 100*(b.wall/a.wall-1);}
    Json report()const{
        require(count&&a.tokens&&b.tokens,"no measurements");
        return {{"requests",count},{"same_response",same},{"same_cache",cache},{"faster",wins},
                {"lost",lost},{"fixed",fixed},{"a",a.report(count)},{"b",b.report(count)},
                {"decode_change_pct",decode_pct()},{"wall_change_pct",wall_pct()}};
    }
};
struct Comparison {
    std::array<Paired,2> orders{};
    Paired all;
    std::map<Text,Paired> modes;
    Words different,cache_delta;
    drafts::Study details;
    // Reuse the published resampling scheme. The chart reports the change
    // in elapsed time, so negate and reverse the time-saving interval.
    Json bounds(bool sampling)const{
        const auto band=schedule::paired(details,sampling);
        return {{"decode_change_pct",{band.rate.low,band.rate.high}},
                {"wall_change_pct",{-band.saved.high,-band.saved.low}}};
    }
};
inline void append(Comparison& c,unsigned order,const Text& task,bool sampling,
                   const Record& x,const Record& y){
    auto times=[](const Record& r){
        return Json{{"tokens",r.tokens},{"seconds",r.seconds},{"first",r.first},
                    {"decode_ms",r.generation*1000},{"ok",r.ok}};
    };
    const auto key=sampling?task.substr(2):task;
    c.details.parts[key+"-task"].append(times(x),times(y));
    if(sampling)c.modes[Text(1,task[0])].push(x,y);
    c.orders[order].push(x,y);c.all.push(x,y);
    const auto label=(order?"BA/":"AB/")+task;
    if(!x.same(y))c.different.push_back(label);
    if(x.cached!=y.cached)c.cache_delta.push_back(label);
}
inline Json finish(const Comparison& c,Model model,u64 seed1,u64 seed2,bool sampling){
    const bool paired=c.different.empty()&&c.cache_delta.empty();
    Json report={{"model",Text(model.name)},{"input_sets",{seed1,seed2}},{"paired",paired},
        {"all",c.all.report()},{"ab",c.orders[0].report()},{"ba",c.orders[1].report()},
        {"different_responses",c.different},{"different_cache",c.cache_delta}};
    if(sampling){
        for(const auto& [mode,stats]:c.modes)report["modes"][mode]=stats.report();
        report["task_groups"]=c.details.parts.size();
    }
    if(paired)report["bootstrap_95"]=c.bounds(sampling);
    return report;
}
// Repository archives omit warm-ups and store only sanitized observations.
// Validate their own schema and rebuild request hashes before using counters.
inline Record archived_record(const Json& obs,u64 prompt){
    Record v;
    v.prompt=prompt;
    v.tokens=count(obs.at("tokens"));v.cached=count(obs.at("cached"));
    v.calls=count(obs.at("calls"));v.notes=count(obs.at("reason_chars"));
    v.seconds=real(obs.at("seconds"));v.first=real(obs.at("first"));
    v.generation=real(obs.at("decode_ms"))/1000;v.prefill=real(obs.at("prefill_ms"))/1000;
    v.ok=obs.at("ok").get<bool>();
    v.text=str(obs.at("sha256"));v.reason=str(obs.at("reason"));v.finish=str(obs.at("finish"));
    require(v.prompt && v.cached<=v.prompt && v.first>0 && v.seconds<86400,"invalid archive counters");
    return v;
}
inline Json archive(const Json& data){
    const auto& runs=data.at("runs");
    const bool sampling=runs.at(0).contains("initial");
    const auto verified=sampling?paired_settings::verify(data):drafts::verify(data);
    const auto model=identify(str(data.at("alias")));
    require(verified.model==model.name,"archive model differs");
    Comparison c;
    for(unsigned order=0;order<2;++order){
        for(const auto& item:runs.at(order).at("samples")){
            const auto task=str(item.at("task"));
            const auto prompt=count(item.at("prompt"));
            const auto a=archived_record(item.at("base"),prompt);
            const auto b=archived_record(item.at("patch"),prompt);
            append(c,order,task,sampling,a,b);
        }
    }
    const auto& baseline=verified.at("all");
    require(c.all.count==baseline.n && c.all.a.passed==baseline.ok &&
            c.all.a.tokens==baseline.base.tokens && c.all.b.tokens==baseline.patch.tokens &&
            c.all.same==c.all.count && c.all.cache==c.all.count,"archive total differs");
    auto out=finish(c,model,count(runs.at(0).at("seed")),count(runs.at(1).at("seed")),sampling);
    out["source"]="archive";
    return out;
}
using Logs=std::array<std::vector<Json>,4>;
inline Json compare(View alias,unsigned seed1,unsigned seed2,const Logs& logs,bool sampling=false){
    const auto model=identify(alias);
    require(seed1&&seed2&&seed1!=seed2&&std::max(seed1,seed2)<=100000,"use two distinct input sets");
    const auto forward=tasks(false,sampling),backward=tasks(true,sampling);
    require(std::equal(forward.begin()+1,forward.end(),backward.rbegin()),"second order must reverse the tasks");
    Comparison c;
    Suite suite;
    for(unsigned order=0;order<2;++order){
        unsigned seed=order?seed2:seed1;
        const auto& list=order?backward:forward;
        const auto& a=logs[order?3:0];const auto& b=logs[order?2:1];
        require(a.size()==list.size()&&b.size()==list.size(),"incomplete input set");
        for(size_t i=0;i<list.size();++i){
            const auto& task=list[i];
            auto key=sampling?task.substr(2):task;
            auto spec=fixed_task(suite,alias,model.family,key,seed);
            if(sampling){
                const Text mode(1,task[0]);
                require(str(a[i].at("mode"))==mode && str(b[i].at("mode"))==mode, "mode differs");
                sample_mode(spec.spec,task[0],seed,i==0);
            }
            const auto& body=spec.spec.at("body");
            if(sampling)require(!body.contains("temperature"),"expected server temperature");
            else require(body.at("temperature")==0,"expected greedy requests");
            const auto hash=sha256(body.dump());
            const auto limit=count(body.at("max_tokens"));
            auto x=read(a[i],task,hash,limit),y=read(b[i],task,hash,limit);
            require(x.prompt==y.prompt,"different tokenized prompts");
            if(i==0)continue;
            append(c,order,task,sampling,x,y);
        }
    }
    return finish(c,model,seed1,seed2,sampling);
}
inline std::vector<Json> load(const fs::path& path,bool sampling=false){
    const size_t lines=sampling?27:29;
    std::ifstream in(path);
    require(in.is_open(),"could not open a run log");
    std::vector<Json> records;
    for(Text line;std::getline(in,line);){
        require(line.size()<=262144 && records.size()<lines,"unexpected log size");
        records.push_back(Json::parse(line));
    }
    require(in.eof()&&records.size()==lines,"unexpected number of records");
    return records;
}
}  // namespace st::compare
