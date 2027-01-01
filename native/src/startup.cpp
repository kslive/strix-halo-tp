// SPDX-License-Identifier: MIT
#include "startup.hpp"
#include "../../experiments/verified-drafts/requests.hpp"
#include <sstream>
namespace st::startup {
namespace {
struct Layout { View id,name,alias; };
constexpr Layout known[]={
    {"flash-q4","Qwen3.8 Flash Next Q4","qwen-quality-pair"},
    {"flash-q2","Qwen3.8 Flash Next Q2","qwen-fast-pair"},
    {"a3b","Qwen4 35B A3B","qwen4-gufo-pair"},
    {"uncensored","Qwen4 35B Uncensored","qwen4-uncensored-pair"}
};
std::pair<u64,u64> launch(const Json& values){
    require(values.is_array() && values.size()==2,"need one reading per station");
    u64 ms=0,bytes=0;
    for(const auto& item:values){
        const auto dt=count(item.at("load_ms")),read=count(item.at("read_bytes"));
        require(item.size()==2 && dt && dt<3600000 && read && read%512==0 && read<(u64{1}<<40),"bad load observation");
        ms=std::max(ms,dt);
        bytes=add(bytes,read);
    }
    return {ms,bytes};
}
Text num(double x,bool ru,int precision=2){
    auto s=fixed(x,precision);
    if(ru)std::replace(s.begin(),s.end(),'.',',');
    return s;
}
}
double Study::seconds(bool after) const{
    double sum=0;
    for(auto& row:runs)sum+=double(after?row.ms_after:row.ms_before);
    return sum/(1000*double(runs.size()));
}
double Study::gib(bool after) const{
    double sum=0;
    for(auto& row:runs)sum+=double(after?row.bytes_after:row.bytes_before);
    return sum/(double(u64{1}<<30)*double(runs.size()));
}
double Study::saved() const{return 100*(1-seconds(true)/seconds(false));}
Study verify(const Json& data){
    const auto alias=str(data.at("alias")),model=str(data.at("model"));
    auto it=std::find_if(std::begin(known),std::end(known),[&](const Layout& k){
        return k.alias==alias && k.name==model;
    });
    require(it!=std::end(known)&&data.size()==4,"unrecognized startup profile");
    const auto& audit=data.at("audit");
    require(audit.is_array()&&audit.size()==2,"audit both shards");
    u64 checked=0,rows=0;
    for(const auto& part:audit){
        auto n=count(part.at("rows")),raw=count(part.at("src")),aligned=count(part.at("aligned"));
        auto bytes=count(part.at("checked"));
        require(part.size()==5 && n && n<100000000 && raw<(u64{1}<<40) && count(part.at("miss"))==0 &&
                n*131072<=bytes && bytes<=raw/2 && bytes<=aligned && aligned%4096==0 &&
                aligned<=bytes+8190*n && aligned<raw,"invalid row audit");
        rows=add(rows,n);checked=add(checked,bytes);
    }
    require(audit[0].at("src")==audit[1].at("src") &&
            rows==2*count(audit[0].at("rows")) && checked==count(audit[0].at("src")),
            "the two shards must account for the original expert rows");
    Study result{Text(it->id),model,{},rows,checked};
    Suite suite;
    std::set<u64> seeds;
    std::set<Text> orders;
    auto& runs=data.at("runs");
    require(runs.is_array()&&runs.size()==2,"need paired starts");
    for(auto& trial:runs){
        const auto seed=count(trial.at("seed"));
        const auto order=str(trial.at("order"));
        const auto& samples=trial.at("samples");
        require(trial.size()==5 && one_of(order,{"AB","BA"}) && seed && seed<=100000 &&
                seeds.insert(seed).second && samples.is_array() && samples.size()>=10,"invalid start pair");
        orders.insert(order);
        auto [a,b]=launch(trial.at("base"));
        auto [c,d]=launch(trial.at("patch"));
        const bool extra=order=="AB" && (it->id=="flash-q4" || it->id=="flash-q2");
        const auto tasks_file = root()/"experiments"/(extra ? "fast-start/broad.txt" :
            order=="AB" ? "verified-drafts/study.txt" : "verified-drafts/mirror.txt");
        std::istringstream input(read_file(tasks_file));
        Text expected;
        require((input>>expected) && expected=="warm" && samples.size()==(extra?35u:28u),
                "incomplete startup comparison");
        size_t passed=0;
        std::set<Text> tasks;
        for(const auto& row:samples){
            const auto task=str(row.at("task"));
            require((input>>expected) && expected==task,"incorrect startup task sequence");
            auto test=fixed_task(suite,alias,"qwen",task,static_cast<unsigned>(seed));
            auto& body=test.spec.at("body");
            require(row.size()==5 && task!="warm" && tasks.insert(task).second && count(row.at("prompt"))>0 &&
                    row.at("request")==sha256(body.dump()),"invalid startup request");
            auto& base=row.at("base");auto& patch=row.at("patch");
            drafts::verify_pair(base,patch,count(body.at("max_tokens")),task);
            passed+=base.at("ok").get<bool>();
        }
        require(!(input>>expected),"missing startup tasks");
        result.runs.push_back({order,seed,a,c,b,d,samples.size(),passed});
    }
    require(orders.size()==2,"missing reverse order");
    return result;
}
// The original controlled comparison has a fixed suite and byte audit.
// Count every later repetition in the chart, including slower starts.
void include_retests(Study& study,const Json& data){
    require(study.runs.size()==2 && data.size()==3 &&
            str(data.at("model"))==study.model,"unexpected load retest");
    const auto alias=str(data.at("alias"));
    const auto match=std::find_if(std::begin(known),std::end(known),[&](const auto& k){
        return k.id==study.id && k.alias==alias && k.name==study.model;
    });
    require(match!=std::end(known),"unexpected model alias");
    const auto& runs=data.at("runs");
    require(runs.is_array() && runs.size()==2,"expected AB and BA retests");
    std::set<u64> seeds;
    for(const auto& item:study.runs)seeds.insert(item.seed);
    Suite suite;
    std::vector<Run> repeats;
    for(const auto& trial:runs) {
        const auto seed=count(trial.at("seed"));
        const auto order=str(trial.at("order"));
        const auto& samples=trial.at("samples");
        require(trial.size()==5 && order==(repeats.empty()?"AB":"BA") &&
                seed && seed<=100000 && seeds.insert(seed).second &&
                samples.is_array() && samples.size()==2,"invalid starting order or samples");
        auto [a,b]=launch(trial.at("base"));
        auto [c,d]=launch(trial.at("patch"));
        size_t passed=0;
        for(auto index:{0u,1u}){
            const auto& row=samples.at(index);
            const auto task=str(row.at("task"));
            require(task==(index?"array":"tool"),"changed retest prompt");
            auto test=fixed_task(suite,alias,"qwen",task,static_cast<unsigned>(seed));
            auto& body=test.spec.at("body");
            require(row.size()==5 && count(row.at("prompt"))>0 &&
                    row.at("request")==sha256(body.dump()),"invalid retest hash");
            auto& base=row.at("base");auto& patch=row.at("patch");
            drafts::verify_pair(base,patch,count(body.at("max_tokens")),task);
            passed+=base.at("ok").get<bool>();
        }
        repeats.push_back({order,seed,a,c,b,d,samples.size(),passed});
    }
    study.runs.insert(study.runs.end(),repeats.begin(),repeats.end());
}
List published(){
    List list;
    for(auto& k:known){
        auto path=root()/"experiments/fast-start/results"/(Text(k.id)+".json");
        if(!fs::exists(path))continue;
        auto study=verify(json(path));
        require(study.id==k.id,"startup file names another model");
        for(const auto& item:study.runs){
            require(double(item.ms_after) < 0.96*double(item.ms_before) &&
                    double(item.bytes_after) < 0.96*double(item.bytes_before),
                    "no consistent saving in startup time and volume");
        }
        auto repeat=path.parent_path().parent_path()/"retests"/path.filename();
        if(fs::exists(repeat))include_retests(study,json(repeat));
        list.push_back(std::move(study));
    }
    require(!list.empty(),"missing launch data");
    return list;
}
Text readiness(const List& list,const Json& data,bool ru){
    require(data.is_object() && !list.empty() && list.size()==data.size(),"unexpected readiness profiles");
    auto tr=[ru](View en,View local){return ru?local:en;};
    std::ostringstream s;
    s<<tr("### Time to a ready API","### Время до готовности API")<<"\n\n"
     <<tr("The chart measures weight loading on the slower host. [These timings](readiness.json) start before the preflight checks and end when the coordinator confirms the model on the API. They include both process launches, polling and the final check. We poll about once per second and record elapsed time to 0.1 s. Small differences can be polling noise. The first generation request comes later.",
           "На графике показано время загрузки весов на более медленной станции. [Эти замеры](readiness.json) начинаются до предварительных проверок и заканчиваются, когда координатор подтвердил доступность модели через API. Время включает запуск двух процессов, опрос и финальную проверку. Опрос идёт примерно раз в секунду, время записано с шагом 0,1 с. Небольшие различия возможны из-за частоты опроса. Первый запрос на генерацию идёт позже.")
     <<"\n\n"<<tr("| Model | Order | Seed | A, s | B, s | B − A, s |","| Модель | Порядок | Набор | A, с | B, с | B − A, с |")
     <<"\n| :-- | :-- | --: | --: | --: | --: |\n";
    for(const auto& model:list){
        const auto& group=data.at(model.id);
        require(group.is_array() && group.size()==model.runs.size() && group.size()==4,
                "need both initial and repeated launch timings");
        for(size_t i=0;i<group.size();++i){
            const auto& item=group.at(i);
            const auto& row=model.runs[i];
            const auto& load=item.at("load_ms");
            const auto& clock=item.at("ready_ds");
            require(item.size()==4 && item.at("order")==row.order && count(item.at("seed"))==row.seed &&
                    load.is_array() && load.size()==2 && clock.is_array() && clock.size()==2 &&
                    count(load.at(0))==row.ms_before && count(load.at(1))==row.ms_after,
                    "mismatched readiness and load measurements");
            auto value=[&](size_t side){
                const auto t=count(clock.at(side));
                require(t>0 && t<6000 && t*100>=count(load.at(side)),"unexpected ready time");
                return double(t);
            };
            const auto a=value(0),b=value(1);
            auto display=[&](double v){return num(v/10.,ru,1);};
            s<<"| "<<model.model<<" | "<<row.order<<" | "<<row.seed<<" | "<<display(a)<<" | "
             <<display(b)<<" | "<<display(b-a)<<" |\n";
        }
    }
    return s.str();
}
Text table(const List& list,bool ru){
    std::ostringstream s;
    s<<(ru?"| Модель | Порядок | Набор | Секунды загрузки | Прочитано, ГиБ | Совпало | Успех |\n":
           "| Model | Order | Seed | Load seconds | GiB read | Matched | Passed |\n")
     <<"| :-- | :-- | --: | --: | --: | --: | --: |\n";
    for(auto& model:list)for(auto& t:model.runs){
        auto diff=[&](u64 a,u64 b,double scale){return num(double(a)/scale,ru)+" → "+num(double(b)/scale,ru);};
        s<<"| "<<model.model<<" | "<<t.order<<" | "<<t.seed<<" | "<<diff(t.ms_before,t.ms_after,1000)
         <<" | "<<diff(t.bytes_before,t.bytes_after,double(u64{1}<<30))<<" | "<<t.answers<<"/"<<t.answers
         <<" | "<<t.passed<<"/"<<t.answers<<" |\n";
    }
    s<<(ru?"\nСверка буферов перед загрузкой на GPU\n\n":"\nBuffer comparison before GPU upload\n\n");
    for(auto& model:list){
        size_t faster=0;
        for(const auto& r:model.runs)faster+=r.ms_after<r.ms_before;
        s<<"- **"<<model.model<<"** · "<<model.rows<<(ru?" участков, ":" ranges, ")
         <<model.checked<<(ru?" байт, среднее время загрузки весов ":" bytes, mean load time ")
         <<num(model.seconds(false),ru)<<" → "<<num(model.seconds(true),ru)<<(ru?" с (":" s (")
         <<num(std::abs(model.saved()),ru,1)
         <<(model.saved()>=0 ? (ru?"% экономии)":"% saved)") : (ru?"% дольше)":"% longer)"))
         <<(ru?". B быстрее в ":". B was faster in ")<<faster<<"/"<<model.runs.size()<<(ru?" парах.":" pairs.")<<"\n";
    }
    s<<'\n'<<readiness(list,json(root()/"experiments/fast-start/readiness.json"),ru);
    return s.str();
}
} // namespace st::startup
