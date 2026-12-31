// SPDX-License-Identifier: MIT
#pragma once
#include "common.hpp"
namespace st::field_transfer {
struct Reply {
    Text response,reason,finish;
    u64 tokens=0,chars=0,hidden=0,tools=0,first=0,last=0,wall=0;
    bool ok=false;
    double rate()const{
        return tokens>1&&last>first?(tokens-1)*1.e6/double(last-first):0.;
    }
    bool same(const Reply& x)const{
        return response==x.response&&reason==x.reason&&finish==x.finish&&tokens==x.tokens&&chars==x.chars&&
               hidden==x.hidden&&tools==x.tools&&ok==x.ok;
    }
};
struct Sample {
    Text task,request;
    size_t group=0,order=0;
    bool control=false;
    u64 seed=0,prompt=0,cache=0;
    std::array<Reply,2> replies;
};
struct Set {
    Text alias,title;
    std::vector<Sample> samples;
};
inline Text hash_value(const Json& data){
    const auto text=str(data);
    require(text.size()==64&&text.find_first_not_of("0123456789abcdef")==Text::npos,"malformed hash");
    return text;
}
inline Reply read_reply(const Json& r){
    require(r.is_object()&&r.size()==11&&r.at("ok").is_boolean(),"unexpected fields in measurement");
    Reply x;
    x.response=hash_value(r.at("response"));x.reason=hash_value(r.at("reason"));
    x.finish=str(r.at("finish"));x.ok=r.at("ok").get<bool>();
    x.chars=count(r.at("chars"));x.hidden=count(r.at("reason_chars"));
    x.tools=count(r.at("tools"));x.tokens=count(r.at("tokens"));
    x.first=count(r.at("first"));x.last=count(r.at("last"));x.wall=count(r.at("wall"));
    require(one_of(x.finish,{"length","tool_calls","stop"})&&x.chars<=1u<<24&&x.hidden<=1u<<24&&
            x.tokens&&x.tokens<=8192&&x.tools<=x.tokens,"invalid reply size or finish");
    require(x.first&&x.first<=x.last&&x.last<=x.wall&&x.wall<=510000000,"invalid wall clock timeline");
    return x;
}
inline Words order(size_t group,size_t reverse){
    require(group<=2&&reverse<=1,"bad group index");
    if(group<2){
        Words names=group?Words{"form_rust","form_cmake","form_ordered","form_config","form_selected","form_schema"}:
                          Words{"form_binding","form_event","form_ledger","form_array","form_table","form_switch"};
        for(auto item:{"flagged","tools","exclude","en_sky","ts_queue"})names.emplace_back(item);
        if(reverse)std::reverse(names.begin(),names.end());
        return names;
    }
    const auto dir=root()/"experiments";
    std::istringstream input(read_file(reverse?dir/"verified-drafts/mirror.txt":dir/"block-schedule/broad.txt"));
    Words names;
    for(Text name;input>>name;)names.push_back(name);
    require(names.size()==(reverse?29u:36u)&&names.front()=="warm","invalid general suite");
    names.erase(names.begin());
    return names;
}
inline Set decode(const Json& data){
    require(data.is_object()&&data.size()==3&&count(data.at("version"))==1,"unsupported series");
    Set result;
    result.alias=str(data.at("alias"));
    const bool deep=result.alias=="deepseek41-q2-pair";
    require(deep||result.alias=="glm-pair","unknown profile");
    result.title=deep?"DeepSeek V4.1 Flash":"GLM-5.3 Flash";
    const std::array<u64,6> seeds{7814,2197,8372,4573,deep?2659u:3767u,deep?5827u:5947u};
    const auto& pairs=data.at("pairs");
    require(pairs.is_array()&&pairs.size()==6,"six paired launches expected");
    std::set<Text> distinct;
    std::map<Text,Text> fixed;
    for(size_t j=0;j<seeds.size();++j){
        const auto& pair=pairs[j];
        const auto& samples=pair.at("samples");
        require(pair.is_object()&&pair.size()==3&&count(pair.at("seed"))==seeds[j]&&
                pair.at("order")==Text(j%2?"BA":"AB"),"unexpected seed or launch order");
        auto names=order(j/2,j%2);
        require(samples.is_array()&&samples.size()==names.size(),"incomplete request set");
        for(size_t k=0;k<samples.size();++k){
            const auto& item=samples[k];
            require(item.is_object()&&item.size()==6&&item.at("task")==names[k],"wrong case or extra field");
            auto& z=result.samples.emplace_back();
            z.task=names[k];z.group=j/2;z.order=j%2;z.seed=seeds[j];
            z.request=hash_value(item.at("request"));
            z.prompt=count(item.at("prompt"));z.cache=count(item.at("cached"));
            require(z.prompt&&z.prompt<=1048576&&z.cache<=z.prompt,"invalid input or KV reuse");
            z.replies[0]=read_reply(item.at("base"));
            z.replies[1]=read_reply(item.at("trial"));
            auto& a=z.replies.front();
            require(a.same(z.replies.back()),"generated answer, tool, grade or finish changed");
            if(j>=4)continue;
            z.control=!z.task.starts_with("form_");
            if(!z.control){
                require(!z.cache&&a.tokens<=2048&&(!a.ok||(a.finish=="stop"&&!a.tools)),
                        "invalid transformation run");
            }
            if(one_of(z.task,{"ts_queue","en_sky"})){
                require(a.tokens==320&&a.finish=="length"&&a.ok,"short open reply");
                require(fixed.emplace(z.task,z.request).first->second==z.request,"fixed prompt changed");
            }else require(distinct.insert(z.request).second,"reused variable prompt");
        }
    }
    require(result.samples.size()==107&&fixed.size()==2&&distinct.size()==36,"incorrect comparison counts");
    return result;
}
struct Summary {
    u64 n=0,ok=0,tokens=0;
    std::array<u64,2> wall{};
    std::array<std::vector<double>,2> rate;
    void append(const Sample& z){
        ++n;ok+=z.replies[0].ok;tokens+=z.replies[0].tokens;
        for(size_t i=0;i<2;++i){
            wall[i]+=z.replies[i].wall;
            if(z.replies[i].rate()>0)rate[i].push_back(z.replies[i].rate());
        }
    }
    double saving()const{
        require(n&&wall[0]&&wall[1],"empty measurement");
        return 100.*(1.-double(wall[1])/double(wall[0]));
    }
    double median(size_t i)const{
        auto values=rate.at(i);
        require(!values.empty(),"no multi-token responses");
        std::sort(values.begin(),values.end());
        auto m=values.size()/2;
        return (values[m]+values[(values.size()-1)/2])/2.;
    }
};
using Groups=std::array<Summary,4>;
inline size_t section_index(const Sample& z){return z.group==2?3:z.control?2:z.group;}
inline Groups summarize(const Set& run){
    Groups out;
    for(const auto& z:run.samples)out.at(section_index(z)).append(z);
    require(out[0].n==12&&out[1].n==12&&out[2].n==20&&out[3].n==63,"invalid group counts");
    return out;
}
inline std::vector<Set> published(){
    std::vector<Set> studies;
    for(const Text id:{"deepseek","glm"}){
        auto path=root()/"experiments/field-transfer"/(id+".json");
        if(!fs::exists(path))continue;
        auto data=decode(json(path));
        require(data.alias==(id=="deepseek"?"deepseek41-q2-pair":"glm-pair"),"misplaced results file");
        studies.emplace_back(std::move(data));
    }
    require(!studies.empty(),"no transfer results");
    return studies;
}
// Compare the client serialization with every measured request offline.
// The original client owns group 0, the new client owns groups 1 and 2.
template<class Make>
void verify_inputs(bool original,Make make){
    for(const auto& run:published()){
        const Text family=run.alias=="glm-pair"?"glm":"deepseek";
        size_t checked=0;
        for(const auto& x:run.samples){
            if((x.group==0)!=original)continue;
            const auto body=make(run.alias,family,x.task,static_cast<unsigned>(x.seed));
            require(sha256(body.dump())==x.request,"input mismatch for "+x.task);
            require(x.replies[0].tokens<=count(body.at("max_tokens")),"response exceeds request budget");
            ++checked;
        }
        require(checked==(original?22u:85u),"unexpected input count");
        std::cout<<run.alias<<": verified "<<checked<<" requests\n";
    }
}
} // namespace st::field_transfer
