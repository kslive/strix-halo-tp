// SPDX-License-Identifier: MIT
#pragma once
#include "../field-transfer/series.hpp"
namespace st::repeated_edits {
using field_transfer::Set;
using field_transfer::Sample;
using field_transfer::Summary;
inline Words requests(size_t i){
    require(i<4,"unexpected batch");
    if(i>1)return field_transfer::order(2,i%2);
    Words list{"sync_swift","sync_python","sync_routes","sync_query","sync_labels","sync_events",
               "flagged","tools","exclude","en_sky","ts_queue"};
    if(i)std::reverse(list.begin(),list.end());
    return list;
}
// The public reader checks the recorded alias and launch seeds against the
// selected profile. The two edit batches are shared by all profiles.
struct StudyProfile {
    View id,alias,title,family;
    u64 forward,reverse;
};
inline constexpr StudyProfile original_profile{
    "deepseek","deepseek41-q2-pair","DeepSeek V4.1 Flash","deepseek",2659,5827
};
inline Set read_paired_study(const Json& data,const StudyProfile& profile){
    require(data.is_object()&&data.size()==3&&count(data.at("version"))==1&&
            data.at("alias")==Text(profile.alias),"unknown study");
    Set result{Text(profile.alias),Text(profile.title),{}};
    const std::array<u64,4> seeds{3481,7883,profile.forward,profile.reverse};
    const auto& pairs=data.at("pairs");
    require(pairs.is_array()&&pairs.size()==seeds.size(),"missing launch");
    std::set<Text> distinct;
    std::map<Text,Text> fixed;
    for(size_t i=0;i<seeds.size();++i){
        const auto& pair=pairs.at(i);
        const auto& rows=pair.at("samples");
        const auto names=requests(i);
        require(pair.is_object()&&pair.size()==3&&count(pair.at("seed"))==seeds[i]&&
                pair.at("order")==Text(i%2?"BA":"AB"),"wrong order or input seed");
        require(rows.is_array()&&rows.size()==names.size(),"unexpected sample count");
        for(size_t j=0;j<names.size();++j){
            const auto& row=rows.at(j);
            require(row.is_object()&&row.size()==6&&row.at("task")==names[j],"unexpected case or field");
            auto& z=result.samples.emplace_back();
            z.seed=seeds[i];z.task=names[j];z.order=i%2;z.group=i>=2?2:0;
            z.request=field_transfer::hash_value(row.at("request"));
            z.prompt=count(row.at("prompt"));z.cache=count(row.at("cached"));
            require(z.prompt&&z.prompt<=1048576&&z.cache<=z.prompt,"invalid input token count");
            z.replies[0]=field_transfer::read_reply(row.at("base"));
            z.replies[1]=field_transfer::read_reply(row.at("trial"));
            const auto& a=z.replies.front();
            require(a.same(z.replies.back()),"answer, tool, length or verdict differs");
            if(i>=2)continue;
            z.control=!z.task.starts_with("sync_");
            if(!z.control){
                require(!z.cache&&a.tokens<=2048&&(!a.ok||(a.finish=="stop"&&!a.tools)),
                        "invalid edit response");
            }
            if(one_of(z.task,{"ts_queue","en_sky"})){
                require(a.tokens==320&&a.finish=="length"&&a.ok,"short control");
                require(fixed.emplace(z.task,z.request).first->second==z.request,"fixed prompt changed");
            }else require(distinct.insert(z.request).second,"duplicate variable input");
        }
    }
    require(result.samples.size()==85&&distinct.size()==18&&fixed.size()==2,"missing case");
    return result;
}
inline Set read_study(const Json& data){
    return read_paired_study(data,original_profile);
}
inline Set published(){
    return read_study(json(root()/"experiments/repeated-edits/deepseek.json"));
}
struct Slice {
    Summary all,valid;
    std::array<Summary,2> orders;
    size_t wins=0;
    void append(const Sample& s){
        all.append(s);
        if(s.replies.front().ok)valid.append(s);
        orders.at(s.order).append(s);
        wins+=s.replies.front().wall>s.replies.back().wall;
    }
};
struct Totals {
    Slice edits,controls,general,combined;
};
inline Totals totals(const Set& run){
    Totals out;
    for(const auto& z:run.samples){
        (z.group==2?out.general:z.control?out.controls:out.edits).append(z);
        out.combined.append(z);
    }
    require(out.edits.all.n==12&&out.controls.all.n==10&&out.general.all.n==63,"unexpected groups");
    return out;
}
inline void check_gate(const Totals& g){
    for(size_t i=0;i<2;++i){
        require(g.edits.orders[i].saving()>5.,"insufficient edit savings");
        require(g.combined.orders[i].saving()>0.,"total time increased");
    }
    require(g.edits.valid.saving()>5.&&g.combined.valid.saving()>0.,"regression on passing responses");
    for(auto window:{&g.controls,&g.general}){
        require(window->all.saving()>-2.5&&window->valid.saving()>-2.5,"regression on controls");
    }
}
template<class Make>void verify_requests(const Set& run,View family,Make make){
    for(const auto& x:run.samples){
        const auto body=make(run.alias,family,x.task,static_cast<unsigned>(x.seed));
        require(sha256(body.dump())==x.request,"input mismatch for "+x.task);
        require(x.replies.front().tokens<=count(body.at("max_tokens")),"response exceeds request budget");
    }
    std::cout<<run.alias<<": verified "<<run.samples.size()<<" requests\n";
}
template<class Make>void verify_inputs(Make make){
    verify_requests(published(),original_profile.family,make);
}
} // namespace st::repeated_edits
