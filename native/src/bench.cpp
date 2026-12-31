// Fixed public workloads. A token budget is a ceiling, never a measured output length.
#include "bench.hpp"
namespace st {
namespace {
const Words held_names{"cpp_ring","ru_lake","ts_search","en_port","go_journal","en_sound",
                       "cpp_mesh","ru_city","sql_book","en_plan","js_diff","ru_garden"};
Text records(){
    std::ostringstream s;s<<std::setfill('0')<<"Read this sequence of numbered records. Find the code for record 417. Return just the code, nothing else.\n";
    for(int i=0;i<620;++i)s<<std::setw(5)<<i<<" value "<<std::setw(6)<<(i*787+761)%1000000<<'\n';
    s<<"Question: what is the code for 417? Return only the digits.";return s.str();
}
void family_check(View s){require(one_of(s,{"qwen","minimax","muse","glm","deepseek"}),"unknown family");}
View bare(View task){return task.starts_with("think_")?task.substr(6):task;}
}
Json settings(View family,bool thinking,u32 budget){
    family_check(family);
    if(family=="minimax"){
        auto effort=thinking?"max":"low";
        Json result={{"reasoning_effort",effort},{"chat_template_kwargs",{{"reasoning_effort",effort}}}};
        if(!thinking)result["reasoning_budget_tokens"]=budget;
        return result;
    }
    if(thinking)return {{"chat_template_kwargs",{{"enable_thinking",true}}},{"reasoning_effort","low"}};
    if(family=="glm")return {{"reasoning_effort","low"},{"reasoning_budget_tokens",0}};
    return {{"chat_template_kwargs",{{"enable_thinking",false}}}};
}
Suite::Suite():prompts(json(root()/"bench/prompts.json")),checks(json(root()/"bench/fixed24.json")){
    Words expected;for(int i=1;i<=24;++i)expected.push_back(Text(i<10?"spot_0":"spot_")+std::to_string(i));
    require(keys(prompts.at("fixed")).size()==10&&keys(prompts.at("test")).size()==4&&keys(checks)==expected,"unexpected suite version");
}
std::vector<Json> Suite::plan(View model,View family,View suite,u32 budget)const{
    if(suite=="glm54-probe"||suite=="glm54-boot"||suite=="glm54-repeat"){
        require(!budget && family=="glm" && model=="glm54-pair","choose GLM-5.4 and a zero budget");
        const auto all=plan(model,family,"api",0);
        std::vector<Json> requests;
        const Words boot{"warm","tool","schema","caps"};
        const Words probe{"warm","py_cache","en_sky","ts_queue","ru_rail","tool","schema",
                          "calc","caps","spot_04","spot_17","think_spot_01"};
        const Words repeat{"warm","py_cache","en_sky","ts_queue","ru_rail","ru_rail","ts_queue","en_sky","py_cache",
                           "tool","schema","calc","caps","spot_04","spot_17","think_spot_01"};
        const auto& tasks=suite=="glm54-repeat"?repeat:(suite=="glm54-probe"?probe:boot);
        for(auto& task:tasks){
            const auto select=[&](const Json& r){return r.at("task")==task;};
            const auto first=std::find_if(all.begin(),all.end(),select);
            require(first!=all.end() && std::all_of(first,all.end(),[&](const Json& r){
                return !select(r)||r==*first;
            }),"missing or ambiguous API request");
            requests.push_back(*first);
        }
        return requests;
    }
    if(suite=="api"){
        // Preserve the serving test's one warm-up and uninterrupted cache history.
        require(!budget && one_of(family,{"glm","qwen","muse","deepseek"}),
                "API retest requires a zero budget and a measured family");
        auto combined=plan(model,family,"speed",0);
        for(const auto part:{"smoke","quality"}){
            auto next=plan(model,family,part,0);
            require(next.size()>1 && next.front()==combined.front(),"API warm-up differs");
            combined.insert(combined.end(),next.begin()+1,next.end());
        }
        return combined;
    }
    if(suite=="edges"){
        require(family=="deepseek" && !budget,"edge probes require DeepSeek and a zero budget");
        std::vector<Json> probes;
        probes.reserve(72);
        for(u32 seed:{104729u,1u,7u,87654321u,0u})for(auto n:{1,2,6,7})for(auto name:{"spot_01","en_sky"}){
            for(auto temperature:{"server","1"}){
                if(!seed && View(temperature)=="1")continue;
                auto& req=probes.emplace_back(spec(model,family,name,0));
                req.at("body").at("max_tokens")=n;
                sampled_plan(std::span<Json>(&req,1),temperature,seed?std::optional<u32>(seed):std::nullopt);
            }
        }
        return probes;
    }
    const bool extended=one_of(suite,{"long-forward","long-reverse"});
    require(!extended||(family=="qwen"&&!budget),"long responses use Qwen without a reasoning budget");
    const bool cross=one_of(suite,{"cross-forward","cross-reverse"});
    require(!cross || (!budget && one_of(family,{"qwen","glm","muse"})),
            "cross trials require Qwen, GLM or Muse and a zero budget");
    const bool held=one_of(suite,{"holdout-forward","holdout-reverse"});
    const bool short_run=one_of(suite,{"short-forward","short-reverse"});
    require(!(held||short_run)||(family=="deepseek"&&!budget),"DeepSeek trials require a zero budget");
    if(held||cross) {
        const auto inputs=json(root()/"experiments/deepseek-projections/holdout.json").at("tasks");
        require(inputs.is_array() && inputs.size()==held_names.size(),"incomplete holdout prompts");
        std::vector<Json> requests{spec(model,family,"warm",0)};
        for(size_t i=0;i<held_names.size();++i) {
            const auto& t=inputs[i];
            auto query=spec(model,family,"warm",0);
            auto input=str(t.at("input"));
            require(str(t.at("task"))==held_names[i] && t.size()==3 &&
                    input.size()>=160 && input.size()<=1024,"wrong holdout task");
            query.at("task")=held_names[i];
            auto& body=query.at("body");
            body.at("messages").at(0).at("content")=std::move(input);
            body.at("max_tokens")=1024;
            requests.push_back(std::move(query));
        }
        if(suite.ends_with("-reverse"))std::reverse(requests.begin()+1,requests.end());
        return requests;
    }
    auto names=tasks(family,extended||short_run?View("speed"):suite,budget);
    if(extended||short_run){
        require(names.size()==21&&names.front()=="warm","invalid speed prompt order");
        if(suite.ends_with("-reverse"))names.erase(names.begin()+1,names.begin()+11);
        else names.resize(11);
    }
    std::vector<Json> requests;
    for(const auto& task:names){
        auto request=spec(model,family,task,budget,suite.starts_with("q397"));
        if(extended&&task!="warm")request.at("body").at("max_tokens")=2048;
        requests.push_back(std::move(request));
    }
    return requests;
}
Words Suite::tasks(View family,View suite,u32 budget)const{
    family_check(family);
    require(one_of(suite,{"q397","q397-screen","speed","budget","smoke","quality"}),"unknown suite");
    require(!suite.starts_with("q397")||family=="qwen","397B uses the Qwen template");
    require(suite!="budget"||family=="minimax","budget suite requires minimax");
    require(suite!="speed"||family!="minimax"||!budget,"MiniMax speed requires a zero budget");
    auto prompts_fixed=keys(prompts.at("fixed"));Words result={"warm"};
    auto extend=[&](const Words& tasks){result.insert(result.end(),tasks.begin(),tasks.end());};
    if(suite=="speed"||suite.starts_with("q397")){
        if(family!="muse")extend(prompts_fixed);
        if(suite!="q397-screen")result.insert(result.end(),prompts_fixed.rbegin(),prompts_fixed.rend());
    }
    if(suite=="smoke")extend(keys(prompts.at("test")));
    if(suite=="q397")extend({"tool","calc","schema","caps","think_calc","ctx_620","ctx_620"});
    if(suite=="budget")extend({"calc","tool","schema"});
    if(one_of(suite,{"q397","quality","budget"})){
        auto names=keys(checks);extend(names);
        if(suite!="budget")for(auto& t:names)result.push_back("think_"+t);
    }
    return result;
}
Json Suite::spec(View model,View family,View task,u32 budget,bool large)const{
    require(!large||family=="qwen","unexpected 397B template");validate_model(model);
    auto key=bare(task);bool thinking=key!=task;
    int limit=320;Text prompt;
    if(key=="warm"){prompt=str(prompts.at(key));limit=26;}
    else if(large&&key=="ctx_620")prompt=records();
    else if(prompts.at("fixed").contains(key))prompt=str(prompts.at("fixed").at(key));
    else if(prompts.at("test").contains(key)){prompt=str(prompts.at("test").at(key));limit=256;}
    else{prompt=str(checks.at(key).at("prompt"));limit=thinking?1024:112;}
    if(family=="minimax"){
        if(key=="warm")limit=128;
        if(key=="tool"||key=="schema")limit=768;
        if(key=="calc"||key.starts_with("spot_"))limit=1024;
        if(key=="caps")limit=512;
    }
    if(large){
        if(thinking)limit=1024;
        else if(key=="tool")limit=210;
        else if(key=="calc")limit=160;
        else if(key=="schema"||key=="caps")limit=128;
    }
    Json body={{"model",model},{"messages",Json::array({{{"role","user"},{"content",prompt}}})},
            {"stream",true},{"stream_options",{{"include_usage",true}}},{"max_tokens",limit},{"temperature",0}};
    if(key=="tool"){body["tools"]=prompts.at("tools");body["tool_choice"]="auto";}
    body.update(settings(family,thinking,budget));return {{"task",task},{"body",std::move(body)}};
}
std::optional<bool> Suite::grade(View task,const Stream& s)const{
    auto key=bare(task);
    if(prompts.at("fixed").contains(key)||std::find(held_names.begin(),held_names.end(),task)!=held_names.end())return {};
    if(!s.done||s.finish.empty()||s.finish=="length")return false;
    auto text=trim(s.content);
    if(key=="tool")return s.calls.size()==1&&s.calls.contains(0)&&s.calls.at(0).first=="check_stock"&&
        strict_json(s.calls.at(0).second,{{"sku","AX-381"},{"warehouse",7}});
    if(!s.calls.empty())return false;
    if(key=="warm")return lower(Text(trim(text,".")))=="ok";
    if(key=="ctx_620")return text==std::to_string(417*787+761);
    if(key=="calc")return trim(text,".")=="44";
    if(key=="schema"){
        text=trim(text,View("\x60"));if(text.starts_with("json"))text.remove_prefix(4);
        return strict_json(trim(text),{{"name","Mira"},{"days",29}});
    }
    if(key=="caps"){Text data(text);std::erase(data,' ');return data=="F6,R2,R4,W5";}
    auto& test=checks.at(key);auto& answer=test.at("answer");auto type=str(test.at("format"));
    if(type=="int")return answer.is_number_integer()&&text==answer.dump();
    if(type=="raw")return text==str(answer);
    if(type=="json")return strict_json(text,answer);
    fail("unknown grading type");
}
Json Suite::row(const Stream& s,const Json& spec,double seconds,bool compare)const{
    auto task=str(spec.at("task"));auto limit=count(spec.at("body").at("max_tokens"));
    count(s.usage.at("completion_tokens"));
    auto result=s.summarize(spec,seconds);
    if(compare)result["digest"]=result.at("sha256");
    for(auto key:{"sha256","valid","calls","deltas"})result.erase(key);
    if(!compare)for(auto key:{"first","last","visible","seconds","rate"}){
        auto& sample=result.at(key);
        if(!sample.is_null())sample=std::nearbyint(real(sample)*100000.)/100000.;
    }
    result["limit"]=limit;result["cache"]=nullptr;
    if(s.usage.contains("prompt_tokens_details")){
        auto& d=s.usage.at("prompt_tokens_details");
        if(d.contains("cached_tokens")&&!d.at("cached_tokens").is_null())result["cache"]=count(d.at("cached_tokens"));
    }
    if(auto valid=grade(task,s))result["valid"]=*valid;
    return result;
}
void sampled_plan(std::span<Json> requests,View temperature,std::optional<u32> seed){
    require(!requests.empty() && one_of(temperature,{"server","0","1"}),"choose server temperature, 0 or 1");
    for(const auto& req:requests){
        const auto& body=req.at("body");
        require(!req.contains("server_temperature") && !body.contains("seed") && body.at("temperature").is_number() &&
                real(body.at("temperature"))==0,"sampling was already set");
    }
    for(auto& req:requests){
        auto& body=req.at("body");
        if(seed)body["seed"]=*seed;
        if(temperature=="server"){
            body.erase("temperature");
            // Inserting an envelope field can invalidate references into ordered_json.
            req["server_temperature"]=true;
        }else body.at("temperature")=temperature=="1"?1:0;
    }
}
Json variable_summary(std::span<const Json> rows,u32 limit){
    require(limit==320||limit==1024||limit==2048,"unknown response limit");
    require(rows.size()==(limit==1024?12:10),"unexpected number of measured answers");
    std::uint64_t total=0;double time=0;
    std::vector<double> rates;
    for(const auto& row:rows){
        auto n=count(row.at("tokens"));
        double first=real(row.at("first")),last=real(row.at("last"));
        auto reason=str(row.at("finish"));
        require(n>=2&&n<=limit&&count(row.at("limit"))==limit&&first>=0&&last>first&&
                count(row.at("chars"))&&!count(row.at("reason_chars"))&&real(row.at("visible"))==first&&
                (reason=="stop"||(n==limit&&reason=="length")),"incomplete answer");
        total+=n-1;time+=last-first;
        rates.push_back((n-1)/(last-first));
    }
    return {{"count",rows.size()},{"median",median(rates)},{"tokens",total+rows.size()},{"pooled",total/time}};
}
Json long_summary(std::span<const Json> rows){
    return variable_summary(rows,2048);
}
Json summary(std::span<const Json> rows,u32 limit){
    require(limit==320||limit==1024,"unknown speed length");
    require(!rows.empty(),"empty speed group");
    std::vector<double> rates,first;
    for(auto& row:rows){
        double t=real(row.at("first")),r=real(row.at("rate"));
        require(count(row.at("tokens"))==limit&&count(row.at("limit"))==limit&&r>0&&count(row.at("chars"))&&
            !count(row.at("reason_chars"))&&real(row.at("visible"))>=t&&t>=0&&str(row.at("finish"))=="length",
            "incomplete speed sample or hidden reasoning");
        rates.push_back(r);first.push_back(t);
    }
    return {{"count",rows.size()},{"median",median(rates)},{"ttft",median(first)},{"pooled",harmonic(rates)}};
}
}
