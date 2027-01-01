// SPDX-License-Identifier: MIT
#include "dialogue.hpp"
#include "result_canvas.hpp"
#include "../../experiments/verified-drafts/requests.hpp"
#include <sstream>

namespace st::dialogue {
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
fs::path location(){return root()/"experiments/dialogue";}
Words order(bool second){
    std::istringstream input(read_file(location()/(second?"again.txt":"chat.txt")));
    Words words;
    for(Text name;input>>name;)words.push_back(name);
    require(words.size()==11 && words.front()=="warm" && std::set<Text>(words.begin(),words.end()).size()==11,
            "need one warmup and ten distinct dialogue turns");
    words.erase(words.begin());
    return words;
}
u64 check_memory(const Json& nodes,bool enabled){
    require(nodes.is_array() && nodes.size()==2,"need memory readings for both GPUs");
    u64 low=u64{1}<<50;
    for(const auto& item:nodes){
        const auto free=count(item.at("free_kib")),used=count(item.at("gtt_bytes")),total=count(item.at("total_bytes"));
        require(item.size()==5 && free && free<(u64{1}<<30) && used && used<total && total<(u64{1}<<40),
                "invalid memory readings");
        require(count(item.at("swap_in"))<(u64{1}<<40) && count(item.at("swap_out"))<(u64{1}<<40),
                "invalid swap counters");
        if(enabled)require(free>=6*1024*1024 && total-used>=(u64{3}<<30) && count(item.at("swap_out"))==0,
                           "insufficient headroom for prefix reuse");
        low=std::min(low,free);
    }
    return low;
}
Json response(const Json& raw,u64 prompt){
    auto hits=count(raw.at("cached")),processed=count(raw.at("processed"));
    require(raw.size()==14 && hits<=prompt && processed==prompt-hits,
            "inconsistent prefix counters");
    auto visible=real(raw.at("visible"));
    const auto first=real(raw.at("first"));
    require(visible>0 && first>=0 && first<=visible && visible<=real(raw.at("seconds")),
            "invalid visible time");
    auto v=raw;
    v.erase("processed");v.erase("visible");
    // Both sides may continue the live session. Check token accounting
    // above, then compare the generated outputs independently of reuse.
    v.at("cached")=0;
    // The latency shown here starts at dispatch and ends on the first
    // visible output. An earlier reasoning-only delta does not count.
    v.at("first")=visible;
    return v;
}
// An identical pair can still return a stale ID. Recover the answer from
// this request's own manifest, including branches and the amended invoice.
Text requested_reference(const Json& body){
    auto& history=body.at("messages");
    const auto text=str(history.back().at("content"));
    require(text.size()>=5 && text.back()=='.',"truncated lookup");
    const auto target=text.substr(text.size()-5,4);
    std::istringstream lines(str(history.at(0).at("content")));
    Text id;
    size_t entries=0;
    for(Text line;std::getline(lines,line);){
        if(!line.starts_with("invoice "))continue;
        std::istringstream words(line);
        Text kind,invoice,label,value,tail;
        require((words>>kind>>invoice>>label>>value) && !(words>>tail) &&
                kind=="invoice" && label=="ref","malformed manifest");
        if(invoice==target){
            require(id.empty(),"ambiguous invoice");
            id=value;
        }
        ++entries;
    }
    require(entries==384 && !id.empty(),"unknown invoice");
    return id;
}
bool matches_reference(const Json& response,const Text& expected){
    if(response.at("calls")!=0 || response.at("finish")!="stop")return false;
    const auto target=str(response.at("sha256"));
    // The test runner accepts trim(content). Validate its raw digest without
    // publishing the output or treating equality across builds as correctness.
    for(const char* pre:{""," ","\n","\r\n","\t","\n\n"})
        for(const char* post:{""," ","\n","\r\n","\t","\n\n"})
            if(sha256(pre+expected+post)==target)return true;
    return false;
}
Text num(double value,bool ru,int digits=2){
    auto s=fixed(value,digits);
    if(ru)std::replace(s.begin(),s.end(),'.',',');
    return s;
}
}
double Study::visible_speedup()const{return follow.base.median_first()/follow.patch.median_first();}
namespace {
Study read_study(const Json& data,bool enforce_policy){
    const auto alias=str(data.at("alias")),model=str(data.at("model")),family=str(data.at("family"));
    auto it=std::find_if(std::begin(profiles),std::end(profiles),[&](const Profile& p){
        return p.alias==alias && p.model==model && p.family==family;
    });
    require(it!=std::end(profiles) && data.size()==6,"unrecognized dialogue profile");
    Study result{};
    result.id=it->id;result.model=model;
    result.existing=it->id=="a3b" || it->id=="uncensored";
    result.gib=result.existing?8:2;
    result.min_free_kib=u64{1}<<50;
    require(data.at("existing")==result.existing && count(data.at("allocated_gib"))==result.gib,
            "cache policy drift");
    auto& sessions=data.at("runs");
    require(sessions.is_array() && sessions.size()==2,"need two dialogue rounds");
    std::set<u64> seeds;
    std::set<Text> receipts;
    Suite suite;
    for(size_t round=0;round<2;++round){
        const auto& run=sessions.at(round);
        const auto& rows=run.at("samples");
        auto seed=count(run.at("seed"));
        const auto tasks=order(round!=0);
        require(run.size()==5 && run.at("order")==Text(round?"BA":"AB") && seed && seed<=100000 &&
                seeds.insert(seed).second && rows.is_array() && rows.size()==tasks.size(),
                "invalid dialogue trial");
        check_memory(run.at("off"),false);
        result.min_free_kib=std::min(result.min_free_kib,check_memory(run.at("ram"),true));
        drafts::Pair batch;
        auto initial_hits=result.hits;
        Json previous=Json::array();
        for(size_t i=0;i<tasks.size();++i){
            const auto& task=tasks[i];
            const auto& row=rows.at(i);
            auto fixture=fixed_task(suite,alias,family,task,static_cast<unsigned>(seed));
            auto& body=fixture.spec.at("body");
            const auto hash=sha256(body.dump());
            const auto prompt=count(row.at("prompt"));
            require(row.size()==6 && row.at("task")==task && row.at("group")==fixture.group &&
                    body.at("temperature")==0 && body.at("max_tokens")==35 && prompt &&
                    row.at("request")==hash && receipts.insert(hash).second,"dialogue fixture changed");
            auto a=response(row.at("off"),prompt),b=response(row.at("ram"),prompt);
            drafts::verify_pair(a,b,35,task);
            require((count(a.at("reason_chars"))==0)==(a.at("reason")==sha256("")),
                    "reasoning length disagrees with digest");
            require(matches_reference(a,requested_reference(body))==a.at("ok"),
                    "lookup verdict disagrees with this manifest");
            result.all.append(a,b);
            (round?result.ba:result.ab).append(a,b);
            const auto& history=body.at("messages");
            if(fixture.group=="initial"){
                if(enforce_policy)require(a.at("ok")==true,"unverified header or correction");
                result.initial.append(a,b);
            }else{
                require(fixture.group=="followup","unexpected turn");
                result.follow.append(a,b);
                batch.append(a,b);
                result.live_hits+=count(row.at("off").at("cached"))>0;
                result.hits+=count(row.at("ram").at("cached"))>0;
                const bool direct=!previous.empty() && history.size()==previous.size()+2 &&
                    std::equal(previous.begin(),previous.end(),history.begin());
                (direct?result.direct:result.branch).append(a,b);
            }
            previous=history;
        }
        if(!enforce_policy)continue;
        require(result.hits>initial_hits,"no reused prefixes in a timed batch");
        require(batch.n==7 && batch.saved()>8,"check follow-up time per round");
    }
    require(result.all.n==20 && result.follow.n==14 && result.initial.n==6 &&
            result.direct.n==9 && result.branch.n==5,"unexpected conversation mix");
    if(enforce_policy)require(result.all.ok>=18 &&
            result.ab.saved()>4 && result.ba.saved()>4 && result.follow.saved()>10 && result.visible_speedup()>1/.85,
            "policy did not qualify");
    return result;
}
} // namespace
// An observation can show a trade-off. Keep the stricter release check separate.
Study inspect(const Json& data){return read_study(data,false);}
Study verify(const Json& data){return read_study(data,true);}
List published(){
    List list;
    for(auto& k:profiles){
        auto path=location()/"results"/(Text(k.id)+".json");
        if(!fs::exists(path))continue;
        auto study=inspect(json(path));
        require(study.id==k.id,"dialogue file names another model");
        list.push_back(std::move(study));
    }
    require(!list.empty(),"missing dialogue study");
    return list;
}
Text table(const List& list,bool ru){
    std::ostringstream s;
    auto cells=[&](const drafts::Pair& p){
        return num(p.base.median_first(),ru,3)+" → "+num(p.patch.median_first(),ru,3);
    };
    s<<(ru?"| Модель | ГиБ | Верно | Повторное использование | Прямые, с | Ветки, с | Все 14, с |"
          :"| Model | GiB | Correct | Reuse | Direct, s | Branch, s | All 14, s |")
     <<"\n| :-- | --: | --: | --: | --: | --: | --: |";
    for(auto& r:list){
        s<<"\n| "<<r.model<<" | "<<r.gib<<" | "<<r.all.ok<<"/20 | "<<r.live_hits<<" → "<<r.hits
         <<" | "<<cells(r.direct)<<" | "<<cells(r.branch)<<" | "<<cells(r.follow)<<" |";
    }
    s<<"\n\n"<<(ru?"| Модель | Первые и изменённые, с | AB, с | BA, с | Всего, с | Экономия |"
                   :"| Model | New and changed, s | AB, s | BA, s | Total, s | Saved |")
     <<"\n| :-- | --: | --: | --: | --: | --: |";
    for(auto& r:list){
        s<<"\n| "<<r.model<<" | "<<cells(r.initial)<<" | ";
        for(auto* p:{&r.ab,&r.ba,&r.all}){
            s<<num(p->base.seconds,ru)<<" → "<<num(p->patch.seconds,ru)<<" | ";
        }
        s<<"**"<<num(r.all.saved(),ru,1)<<"%** |";
    }
    return s.str();
}
} // namespace st::dialogue

#include "branch_check.inc"
