// SPDX-License-Identifier: MIT
#include "drafts.hpp"
#include "../../experiments/verified-drafts/requests.hpp"
#include <sstream>

namespace st::drafts {
namespace {
struct Profile {View id,model,alias,family;};
constexpr Profile profiles[]={
    {"muse","Muse Glimmer 1.5 30B","glimmer-pair","muse"},
    {"dense","Qwen3.8 27B","qwen-27b-pair","qwen"},
    {"flash-q2","Qwen3.8 Flash Next Q2","qwen-fast-pair","qwen"},
    {"flash-q4","Qwen3.8 Flash Next Q4","qwen-quality-pair","qwen"},
    {"a3b","Qwen4 35B A3B","qwen4-gufo-pair","qwen"},
    {"uncensored","Qwen4 35B Uncensored","qwen4-uncensored-pair","qwen"},
    {"glm","GLM-5.3 Flash","glm-pair","glm"},
    {"deepseek","DeepSeek V4.1 Flash","deepseek41-q2-pair","deepseek"}
};
fs::path location(){return root()/"experiments/verified-drafts";}
Words sequence(bool reverse){
    std::istringstream input(read_file(location()/(reverse?"mirror.txt":"study.txt")));
    Words words;
    for(Text name;input>>name;)words.push_back(name);
    require(words.size()==29&&words.front()=="warm"&&std::set<Text>(words.begin(),words.end()).size()==29,
            "expected one warmup and 28 distinct draft tests");
    words.erase(words.begin());
    return words;
}
bool hash_text(const Json& j){
    auto h=str(j);
    return h.size()==64&&h.find_first_not_of("0123456789abcdef")==Text::npos;
}
void response(const Json& obs,u64 limit,u64 expected_cache){
    const auto n=count(obs.at("tokens"));
    require(obs.size()==12&&n&&n<=limit&&obs.at("ok").is_boolean()&&
            hash_text(obs.at("sha256"))&&hash_text(obs.at("reason"))&&
            count(obs.at("cached"))==expected_cache&&count(obs.at("calls"))<=n&&
            count(obs.at("reason_chars"))<=(u64(1)<<30)&&
            one_of(str(obs.at("finish")),{"stop","length","tool_calls"}),"bad draft observation");
    auto end=real(obs.at("seconds")),first=real(obs.at("first"));
    auto dec=real(obs.at("decode_ms")),prefill=real(obs.at("prefill_ms"));
    require(first>=0&&first<=end&&end>0&&dec>0&&prefill>=0&&
            dec+prefill<=end*1000+5,"inconsistent draft timers");
}
}
void verify_pair(const Json& a,const Json& b,u64 limit,View name,u64 expected_cache){
    for(auto* obs:{&a,&b})response(*obs,limit,expected_cache);
    for(auto key:{"sha256","finish","reason","reason_chars","calls","tokens","ok"})
        require(a.at(key)==b.at(key),"mismatch in "+Text(key)+" for "+Text(name));
}
double Timing::rate() const {
    require(tokens&&decode_ms>0,"empty decode data");
    return double(tokens)*1000/decode_ms;
}
double Timing::median_first() const {
    auto t=first;
    require(!t.empty(),"no first events");
    std::sort(t.begin(),t.end());
    return (t[(t.size()-1)/2]+t[t.size()/2])/2;
}
void Timing::append(const Json& v){
    tokens=add(tokens,count(v.at("tokens")));
    seconds+=real(v.at("seconds"));
    first.push_back(real(v.at("first")));
    decode_ms+=real(v.at("decode_ms"));
}
double Pair::saved() const {
    require(base.seconds>0,"missing baseline");
    return 100*(1-patch.seconds/base.seconds);
}
double Pair::speedup() const {
    require(patch.seconds>0,"missing patch");
    return base.seconds/patch.seconds;
}
void Pair::append(const Json& a,const Json& b){
    base.append(a);patch.append(b);++n;
    ok+=a.at("ok").get<bool>();
    wins+=real(b.at("seconds"))<real(a.at("seconds"));
}
static Study verify_group(const Json& data,bool extra){
    const auto alias=str(data.at("alias")),model=str(data.at("model")),family=str(data.at("family"));
    auto it=std::find_if(std::begin(profiles),std::end(profiles),[&](const Profile& p){
        return p.alias==alias && p.model==model && p.family==family;
    });
    require(it!=std::end(profiles)&&data.size()==4,"unrecognized draft profile");
    const auto& sessions=data.at("runs");
    const size_t rounds=extra&&it->id!="dense"?1:2;
    require(sessions.is_array()&&sessions.size()==rounds,"unexpected number of pairs of sessions");
    Study result{Text(it->id),model,{}};
    Suite suite;
    std::set<u64> seeds;
    auto tasks=sequence(false);
    if(extra){
        tasks={"think_spot_01","sample","reason","extended_go_pool","extended_ru_weather","archive","deep"};
        std::istringstream input(read_file(location()/"depth.txt"));
        Words group;
        for(Text name;input>>name;)group.push_back(name);
        require(group.size()==tasks.size()+1&&group.front()=="warm"&&
                std::equal(tasks.begin(),tasks.end(),group.begin()+1),"changed depth suite");
    }
    for(size_t round=0;round<rounds;++round){
        const auto& run=sessions.at(round);
        const auto& samples=run.at("samples");
        auto order=str(run.at("order"));
        const auto seed=count(run.at("seed"));
        if(round&&!extra)std::reverse(tasks.begin(),tasks.end());
        require((extra||tasks==sequence(round!=0))&&order==(round?"BA":"AB")&&run.size()==3&&
                seed>0&&seed<=100000&&seeds.insert(seed).second&&
                samples.is_array()&&samples.size()==tasks.size(),"invalid order, set or sample count");
        for(size_t i=0;i<tasks.size();++i){
            const auto& r=samples.at(i);
            const auto& task=tasks.at(i);
            auto fixture=fixed_task(suite,alias,family,task,static_cast<unsigned>(seed));
            auto& body=fixture.spec.at("body");
            if(extra&&task=="sample"){
                require(body.at("temperature")==0.65&&body.at("seed")==7157,"changed sampling settings");
            }else{
                require(body.at("temperature")==0,"expected greedy draft request");
            }
            require(r.size()==6&&r.at("task")==task&&r.at("group")==fixture.group&&
                    r.at("request")==sha256(body.dump())&&count(r.at("prompt"))>0,
                    "changed draft request "+task);
            const auto& a=r.at("base");const auto& b=r.at("patch");
            verify_pair(a,b,count(body.at("max_tokens")),task);
            auto group=one_of(task,{"locate","long"})?"long":
                       fixture.group=="free"?"open":body.contains("tools")?"tools":
                       fixture.group=="quality"?"checks":"data";
            auto add_pair=[&](Text key){result.parts[key].append(a,b);};
            add_pair("all");add_pair(order);add_pair(group);add_pair(task+"-task");
            if(a.at("ok").get<bool>()){
                add_pair("passed");add_pair(Text(group)+"-passed");add_pair(order+"-passed");
            }
        }
    }
    return result;
}
Study verify(const Json& data){return verify_group(data,false);}
Study verify_depth(const Json& data){return verify_group(data,true);}
List published_depth(){
    List list;
    for(const auto& item:profiles){
        auto path=location()/"depth"/(Text(item.id)+".json");
        auto study=verify_depth(json(path));
        require(study.id==item.id,"mismatched depth file");
        list.push_back(std::move(study));
    }
    return list;
}
List published(){
    List list;
    for(const auto& item:profiles){
        auto path=location()/"results"/(Text(item.id)+".json");
        if(!fs::exists(path))continue;
        auto study=verify(json(path));
        require(study.id==item.id,"file names another model");
        list.push_back(std::move(study));
    }
    require(!list.empty(),"missing verified draft results");
    return list;
}
} // namespace st::drafts
