#include "../../experiments/engine-pairs/results.hpp"
#include "../../experiments/edit-cursor/observations.hpp"
#include "../../experiments/repeated-edits/overview.hpp"
#include "pages.hpp"
#include "drafts.hpp"
#include "schedule.hpp"
#include "../../experiments/field-transfer/engine.hpp"
#include "transfer_load.hpp"
#include "../../experiments/paired-load/shared_rows.hpp"
namespace st::pages {
namespace {
constexpr std::array<Label,8> labels={{
    {q4,"Qwen4 35B A3B","RX4","engines/gufo/rx4.patch"},
    {uncensored,"Qwen4 35B Uncensored","Gufo","engines/gufo/engine.patch"},
    {fast,"Qwen3.8 Flash Next Q2","RX4","engines/gufo/rx4.patch"},
    {"qwen38-flash-next-q4","Qwen3.8 Flash Next Q4","RX4","engines/gufo/rx4.patch"},
    {muse,"Muse Glimmer 1.5 30B","Muse","engines/muse/engine.patch"},
    {deep,"DeepSeek V4.1 Flash","DSpark","experiments/deepseek-overlap/"},
    {glm,"GLM-5.3 Flash","Laguna","engines/laguna/engine.patch"},
    {"qwen38-27b","Qwen3.8 27B","Gufo","engines/gufo/engine.patch"}
}};
constexpr View head="| Model | Quant | Window | One | Two | Gain | Pair TTFT |\n| :-- | :-- | --: | --: | --: | --: | --: |\n";
Text group(u64 count){
    auto s=std::to_string(count);
    for(size_t i=s.size();i>3;i-=3)s.insert(i-3,1,',');
    return s;
}
size_t passed(const Json& answers){
    require(answers.is_array()&&answers.size()==24,"expected 24 verdicts");
    size_t correct=0;for(auto& x:answers)correct+=x.get<bool>();return correct;
}
Text label(View name,View id){
    return "["+Text(name)+"](models/"+Text(id)+"/)";
}
u64 near_limit(const Json& end,u64 window){
    auto input=count(end.at("prompt"));
    require(count(end.at("completion"))==320&&add(input,320)<=window&&real(end.at("decode_tps"))>0,"invalid long run");
    return input;
}
}
Measurements decode(const Json& rows,bool reverse){
    require(rows.is_array(),"expected speed records");
    Measurements result;auto order=ordered_tasks(reverse);
    for(auto& row:rows){
        if(row.contains("limit")&&count(row.at("limit"))!=320)continue;
        auto& s=result.samples.emplace_back(row);
        require(s.tokens==320&&s.last>s.first&&s.first>0&&std::abs(319./s.interval()-s.rate)<.02,"invalid speed record");
        if(row.contains("visible")){
            auto shown=real(row.at("visible"));require(s.first<=shown&&shown<=s.last,"invalid visible interval");
        }else require(s.same.value_or(false)&&getstr(row,"finish")=="length","missing visible token time");
        require(s.last<=real(row.at("seconds"))&&!count(row.at("reason_chars"))&&count(row.at("chars")),"incomplete output");
    }
    require(result.samples.size()==order.size(),"wrong task count");
    for(size_t i=0;i<order.size();++i)require(result.samples[i].task==order[i],"wrong task order");
    return result;
}
Measurements deployment(const Json& data) {
    // The main chart follows the deployed 20-stream API run. Keep the 1M
    // loader baseline intact for comparisons with the historical scanner.
    const auto& rows=data.at("speed");
    require(data.size()==9 && count(data.at("context"))==1048576 && str(data.at("spec"))=="dspark" &&
            data.at("thinking").is_boolean() && !data.at("thinking").get<bool>() &&
            count(data.at("temperature"))==0 && count(data.at("width"))==2 &&
            count(data.at("ahead"))==4 && str(data.at("preview"))=="agree" &&
            str(data.at("selector"))=="split-ahead-2","unexpected deployment recipe");
    const auto result=decode(rows);
    const auto proof=json(root()/"experiments/deepseek-overlap/requests.json").at("groups").at(0);
    require(str(proof.at("group"))=="greedy","missing original responses");
    const auto& base=proof.at("runs").at(0);
    require(str(base.at("variant"))=="base" && count(base.at("width"))==0 && count(base.at("ahead"))==0 &&
            count(base.at("temperature"))==0 && base.at("streams").size()==10,"missing baseline");
    constexpr u64 inputs[]{39,37,39,42,55,41,40,45,40,57};
    require(rows.size()==20 && result.samples.size()==20,"incomplete deployment run");
    std::set<Text> distinct;
    for(size_t i=0;i<rows.size();++i) {
        const auto& row=rows[i];
        const auto key=i<10?i:19-i;
        require(row.size()==12 && count(row.at("prompt"))==inputs[key] &&
                str(row.at("finish"))=="length" && row.at("same").get<bool>() &&
                is_hash(str(row.at("digest")),64),"invalid deployment row");
        require(str(row.at("digest"))==str(rows[key].at("digest")) &&
                count(row.at("chars"))==count(rows[key].at("chars")),"inconsistent API repeat");
        distinct.insert(str(row.at("digest")));
        const auto& reference=base.at("streams").at(key);
        require(str(reference.at(0))==str(row.at("task")) && str(reference.at(5))==str(row.at("digest")) &&
                count(reference.at(2))==320 && real(row.at("seconds"))<600 &&
                std::abs(real(row.at("rate"))-319./(real(row.at("last"))-real(row.at("first"))))<1e-8,
                "deployment differs from the baseline");
        result.samples[i].check(320);
    }
    require(distinct.size()==10,"missing independent replies");
    return result;
}
List models(){
    std::set<Text> known={Text(big),Text(mini),Text(glm54)},dirs;
    for(auto& m:labels)require(known.insert(Text(m.id)).second,"duplicate model");
    for(auto& d:fs::directory_iterator(root()/"models"))if(d.is_directory())dirs.insert(d.path().filename().string());
    require(known==dirs,"update the active and archived model lists");
    List list;
    for(auto& tag:labels){
        Entry m{tag,0,{},{}};
        if(m.id==deep){
            const auto d=json(model_dir(m.id)/"deployed.json");
            m.context=count(d.at("context"));
            m.pair=deployment(d);
        }else{
            auto d=json(model_dir(m.id)/"measurements.json");auto& p=d.at("passes");
            bool rev=getstr(d,"engine")=="muse";m.context=count(d.at("context"));
            if(p.contains("one"))m.single=decode(p.at("one").at("rows"),rev).central();
            m.pair=decode(p.at("two").at("rows"),rev);
        }
        require(m.context==262144||m.context==1048576,"unexpected window");
        require(fs::exists(root()/m.link),"missing source "+Text(m.link));
        list.push_back(std::move(m));
    }
    std::stable_sort(list.begin(),list.end(),[](auto& a,auto& b){return a.pair.central()>b.pair.central();});
    return list;
}
Focus focus(const Entry& ds){
    auto code=ds.pair.group({"py","go","ts","rust"}),prose=ds.pair.group({"ru","en"});
    require(ds.id==deep&&code.samples.size()==8&&prose.samples.size()==12,"unexpected DeepSeek groups");
    const auto starts=relay::verify(json(root()/"experiments/paired-load/starts.json"),strix_relay::kEighths);
    require(starts.pairs.size()==8,"expected eight paired starts");
    auto hits=[](const Measurements& m)->size_t{
        return std::count_if(m.samples.begin(),m.samples.end(),[](auto& s){return s.rate>=50;});
    };
    return {code.pooled(),prose.pooled(),starts.base.ready,starts.trial.ready,hits(code),hits(prose)};
}
// Source for both main SVG layouts and both model tables. The API median
// and pooled model-side rate intentionally have independent denominators.
const TaskRates& task_speeds(){
    static const auto rates=[]{
        TaskRates rows;
        for(const auto& record:engine_pairs::direct(edit_cursor::latest(repeated_edits::latest(field_transfer::latest(schedule::current(drafts::published(), schedule::results())))))){
            const auto& v=record.at("all");
            require(v.n==56 && v.base.tokens==v.patch.tokens &&
                    std::count_if(labels.begin(),labels.end(),[&](const auto& m){
                        return m.name==record.model;
                    })==1,"unmatched workload in main chart");
            require(rows.emplace(record.model,TaskSpeed{v.base.rate(),v.patch.rate()}).second,
                    "duplicate workload in main chart");
        }
        return rows;
    }();
    return rates;
}
Text table(const List& list,bool ru){
    std::ostringstream s;
    s<<tr(ru,"| Model · context | Single | Pair | Gain | Source | 56 requests · before → after |","| Модель · окно | Одна | Пара | Прирост | Код | 56 запросов · до → после |")
     <<"\n| :-- | --: | --: | --: | :-- | --: |\n";
    for(auto& m:list) {
        s<<"| "<<label(m.name,m.id)<<" · "<<m.window()<<" | "<<(m.single?fmt(*m.single,ru):"—")
         <<" | **"<<fmt(m.pair.central(),ru)<<"** | "<<gain(m,ru)<<" | ["
         <<m.engine<<"]("<<m.link<<")";
        if(!m.profile.empty())
            s<<" · ["<<m.profile<<"](models/"<<m.id
             <<(m.profile=="base"?"/#current-two-gpu-api)":"/#matched-engine-tests)");
        auto it=task_speeds().find(m.name);
        s<<" | ";
        if(it==task_speeds().end())s<<"—";
        else s<<fmt(it->second.before,ru)<<" → **"<<fmt(it->second.after,ru)<<"**";
        s<<" |\n";
    }
    return s.str();
}
std::pair<Text,Text> detailed(const List& list,bool ru){
    std::ostringstream times,quality;
    times<<tr(ru,head,"| Модель | Квантование | Окно | Одна | Две | Прирост | Первый токен |\n| :-- | :-- | --: | --: | --: | --: | --: |\n");
    quality<<tr(ru,"| Pair | Input tokens | Long tok/s | Standard | Thinking |",
        "| Пара | Токенов на входе | На длинном вводе, ток/с | Обычный | С рассуждением |")
        <<"\n| :-- | --: | --: | --: | --: |\n";
    for(auto& m:list){
        auto path=model_dir(m.id);
        auto data=json(path/(m.id==deep?"checks.json":"measurements.json"));
        auto name=label(m.id==deep?"DeepSeek V4.1 Flash 1214":str(data.at("name")),m.id);
        auto q=str(data.at(m.id==deep?"format":"quant"));
        times<<"| "<<name<<" | "<<q<<" | "<<m.window()<<" | "<<(m.single?fmt(*m.single,ru):"—")<<" | **"
             <<fmt(m.pair.central(),ru)<<"** | "<<gain(m,ru)<<" | "<<group(std::nearbyint(m.pair.first_ms()))<<tr(ru," ms"," мс")<<" |\n";
        quality<<"| "<<name<<" · "<<q<<" | ";
        if(m.id==glm54){
            const auto& [direct,thinking]=m.checks.value();
            quality<<"— | — | "<<direct<<"/24 | "<<thinking<<"/24 |\n";
            continue;
        }
        if(m.id==deep){
            auto ledger=json(path/"retrieval.json");auto& tests=ledger.at("tests");
            auto it=std::find_if(tests.begin(),tests.end(),[&](const Json& t){return count(t.at("context"))==m.context;});
            require(it!=tests.end()&&it->at("exact").get<bool>()&&count(it->at("matches"))==3&&
                    it->at("ordered").get<bool>()&&count(it->at("completion_tokens"))==10,"missing retrieval result");
            auto& a=data.at("items");require(a.is_array()&&a.size()==48,"DeepSeek checks");
            int direct=0,thinking=0;
            for(size_t i=0;i<48;++i)(i<24?direct:thinking)+=a[i].at("valid").get<bool>();
            quality<<group(count(it->at("prompt_tokens")))<<" | — | "<<direct<<"/24 | "<<thinking<<"/24 |\n";
        }else{
            auto& end=data.at("near_limit");auto& passes=data.at("passes");auto& p=passes.at("two");
            if(passes.contains("one")){
                passed(passes.at("one").at("standard"));passed(passes.at("one").at("thinking"));
            }
            const auto scores=m.checks.value_or(std::make_pair(passed(p.at("standard")),passed(p.at("thinking"))));
            quality<<group(near_limit(end,m.context))<<" | "<<fmt(real(end.at("decode_tps")),ru)<<" | "
                   <<scores.first<<"/24 | "<<scores.second<<"/24 |\n";
        }
    }
    return {times.str(),quality.str()};
}
Text archive(){
    auto data=json(model_dir(big)/"measurements.json"),prev=json(model_dir(big)/"earlier-pair.json");
    auto& p=data.at("passes").at("two");auto& old=prev.at("earlier");auto& now=p.at("rows");
    auto a=decode(old),b=decode(now);
    require(count(prev.at("stations"))==2&&count(prev.at("context"))==262144&&count(data.at("context"))==262144&&old.size()==now.size(),"archive context");
    for(size_t i=0;i<old.size();++i){
        require(old[i].at("task")==now[i].at("task")&&old[i].at("prompt")==now[i].at("prompt")&&
            real(old[i].at("rate"))<real(now[i].at("rate")),"archive controls");
    }
    auto claim=fmt(a.central())+" to "+fmt(b.central())+" tok/s (+"+fmt(100*(b.central()/a.central()-1))+"%)";
    require(read_file(root()/"ARCHIVE.md").find(claim)!=Text::npos,"update 397B trial");
    auto mini_data=json(model_dir(mini)/"target.json");Json samples=Json::array();
    for(auto& row:mini_data.at("pairs")){
        auto t=row.at("dspark");t["task"]=row.at("task");samples.push_back(std::move(t));
    }
    auto pilot=decode(samples);auto& end=data.at("near_limit");
    std::ostringstream out;
    out<<head<<"| "<<label("Qwen3.5-397B-A17B",big)<<" | UD-IQ4_XS | 256K | — | **"<<fmt(b.central())
       <<"** | — | "<<fixed(b.first_ms(),0)<<" ms |\n"
       <<"| "<<label("MiniMax M3.1 Flash · pilot",mini)<<" | UD-IQ3_S | 1,000,000 | — | **"
       <<fmt(pilot.central())<<"** | — | "<<group(std::nearbyint(pilot.first_ms()))<<" ms |\n\n"
       <<"The 397B run at "<<group(near_limit(end,262144))<<" input tokens delivered **"<<fmt(real(end.at("decode_tps")))
       <<" tok/s**. Exact scores were "<<passed(p.at("standard"))<<"/24 with direct answers and "
       <<passed(p.at("thinking"))<<"/24 with thinking. MiniMax used a different allowance.\n";
    return out.str();
}
}
