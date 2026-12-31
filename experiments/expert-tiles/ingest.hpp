// SPDX-License-Identifier: MIT
#pragma once
#include "../verified-drafts/requests.hpp"
#include "../paired-upload/startup.hpp"

namespace st::ingest {
using upload::number;
struct Sample {
    double read, first, total;
    u64 same, passed;
    bool located;
};
struct Series {
    Text tiles, exchange;
    std::vector<Sample> runs;
    double mid(double Sample::*field)const{
        std::vector<double> values;
        for(const auto& item:runs)values.push_back(item.*field);
        return median(values);
    }
};
using Keys=std::pair<u64,unsigned>;
using Results=std::map<Keys,Series>;

inline unsigned policy(View block,View channel,u64 ub){
    require(ub==128 || ub==256 || ub==512 || ub==1024 || ub==2048,"invalid microbatch");
    require(block=="off" || (ub<=512 && (block=="routed" || (block=="wide" && ub==512))),
            "invalid Vulkan selector");
    require(channel=="default" || channel=="chunk" || channel=="frames","invalid send mode");
    const unsigned transfer=channel=="default"?0u:channel=="chunk"?1u:2u;
    return transfer*3u+(block=="routed"?1u:block=="wide"?2u:0u);
}

// Recreate the seven measured requests using the public probe. No user
// prompts, model output or machine-specific command lines are required.
inline Results read(const Json& data){
    const Words names{"locate","py_cache","en_sky","tool","schema","caps","calc"};
    const std::array<u64,7> sizes{7375,46,46,196,42,41,50};
    const Suite suite;
    Words requests;
    for(const auto& task:names){
        const auto test=fixed_task(suite,"glm54-pair","glm",task,78);
        requests.push_back(sha256(test.spec.at("body").dump()));
    }
    require(data.is_array() && data.size()>=2 && data.size()<=48,"invalid GLM input series");
    std::map<u64,Words> reference;
    std::set<Text> seen;
    std::map<Text,Json> identity;
    Results groups;
    for(const auto& obj:data){
        const auto ub=count(obj.at("ubatch"));
        const auto key=str(obj.at("tiles"));
        const auto& rows=obj.at("rows");
        const auto channel=str(obj.at("exchange"));
        const unsigned k=policy(key,channel,ub);
        require(obj.size()==4 && rows.is_array() && rows.size()==names.size(),"invalid comparison");
        require(seen.insert(sha256(rows.dump())).second,"reused measurement");
        auto& bin=groups[{ub,k}];
        bin.tiles=key;
        bin.exchange=channel;
        auto& control=reference[ub];
        const bool start=control.empty();
        require(!start||!k,"measure baseline first");
        Sample sample{};
        for(size_t j=0;j<names.size();++j){
            const auto& r=rows.at(j);
            const auto id=str(r.at("answer_id"));
            const auto passed=r.at("valid").get<bool>();
            const auto pre=count(r.at("prefill_us")),first=count(r.at("first_us")),wall=count(r.at("wall_us"));
            const auto n=count(r.at("tokens"));
            require(r.size()==10 && r.at("request")==requests[j] && r.at("task")==names[j] &&
                    count(r.at("prompt"))==sizes[j] && count(r.at("cached"))==0 &&
                    n>0 && n<=4096 && pre>0 && first>=pre && wall>=first && wall<3600000000ULL &&
                    id.size()==64 && id.find_first_not_of("0123456789abcdef")==Text::npos,
                    "inconsistent GLM input record");
            if(j==1||j==2)require(n==320 && passed,"truncated GLM open answer");
            const Json mark{names[j],n,passed};
            auto [it,inserted]=identity.emplace(id,mark);
            require(inserted||it->second==mark,"conflicting answer fingerprint");
            if(start)control.push_back(id);
            if(!j){
                sample.read=static_cast<double>(pre)/1e6;
                sample.first=static_cast<double>(first)/1e6;
                sample.located=passed;
            }
            sample.total+=static_cast<double>(wall)/1e6;
            sample.same+=control.at(j)==id;
            sample.passed+=passed;
        }
        bin.runs.push_back(sample);
    }
    for(const auto& [key,bin]:groups){
        const auto [ub,id]=key;
        require(groups.at({ub,0}).runs.size()==bin.runs.size() && bin.runs.size()<=8,
                "unbalanced comparison");
        if(id>=3)require(groups.count({ub,id%3})==1,"missing transport control");
    }
    for(const u64 n:{128u,512u})
        require(groups.count({n,0}) && groups.count({n,1}),"incomplete tile control");
    return groups;
}
inline Text table(const Results& groups,bool ru){
    std::ostringstream s;
    s<<(ru?"| Микробатч | Блоки | Обмен | Ввод, с | Ток/с ввода | Первый токен, с | Всего, с | Поиск | Проверки | Совпало |\n":
           "| Microbatch | Tiles | Exchange | Input, s | Input tok/s | First token, s | Total, s | Lookup | Checks | Matched |\n")
     <<"|--:|:--|:--|--:|--:|--:|--:|--:|--:|--:|\n";
    for(const auto& [key,bin]:groups){
        const auto& q=bin.runs;
        u64 located=0,passed=0,matched=0;
        for(const auto& a:q){located+=a.located;passed+=a.passed;matched+=a.same;}
        const double t=bin.mid(&Sample::read);
        s<<"| "<<key.first<<" | "<<bin.tiles<<" | "<<bin.exchange<<" | "<<number(t,2,ru)
         <<" | "<<number(7375/t,2,ru)<<" | "<<number(bin.mid(&Sample::first),2,ru)
         <<" | "<<number(bin.mid(&Sample::total),2,ru)<<" | "<<located<<"/"<<q.size()
         <<" | "<<passed<<"/"<<7*q.size()<<" | "<<matched<<"/"<<7*q.size()<<" |\n";
    }
    return s.str();
}
// Contrast a transport change against the same tile shape. Keep the
// unmodified control at this microbatch separate from the 128-token run.
inline Text effects(const Results& groups,bool ru){
    std::ostringstream s;
    s<<(ru?"| Микробатч | Блоки | Обмен | Только блоки | Только обмен | Суммарно при том же размере |\n":
           "| Microbatch | Tiles | Exchange | Tiles alone | Exchange alone | Combined at this size |\n")
     <<"|--:|:--|:--|--:|--:|--:|\n";
    auto delta=[&](double after,double before){
        const double change=100.0*(after/before-1.0);
        const auto sign=std::abs(change)<0.005?"":change<0?"−":"+";
        return Text(sign)+number(std::abs(change),2,ru)+"%";
    };
    for(const auto& [key,mode]:groups){
        const auto [ub,id]=key;
        if(!id)continue;
        const double t=mode.mid(&Sample::read);
        const double base=groups.at({ub,0}).mid(&Sample::read);
        const double tiles=groups.at({ub,id%3u}).mid(&Sample::read);
        s<<"| "<<ub<<" | "<<mode.tiles<<" | "<<mode.exchange<<" | "
         <<(id%3u?delta(tiles,base):Text("—"))<<" | "<<(id>=3u?delta(t,tiles):Text("—"))
         <<" | "<<delta(t,base)<<" |\n";
    }
    return s.str();
}
} // namespace st::ingest
