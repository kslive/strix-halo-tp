// SPDX-License-Identifier: MIT
#pragma once
#include "../verified-drafts/compare.hpp"

namespace st::sampled_rows {
struct Result {
    Text id,model;
    Json fixed_rng;
    std::map<Text,compare::Paired> cuts,independent;
    size_t greedy_count{},greedy_passed{},open_caps{},measured_passes{};
};
using Results=std::vector<Result>;

// Use the identical request plan twice. Only the diagnostic builds replay the
// initial random state. Different responses on the stock RNG can have different
// lengths. Keep their pass/fail counts apart from the matched timing data.
inline Result verify(const Json& paired,const Json& live,const Json& greedy,const Json& extra){
    const auto fixed_report=compare::archive(paired);
    const auto zero=compare::archive(greedy);
    require(fixed_report.contains("modes") && !zero.contains("modes"),"wrong protocol");
    const auto alias=str(paired.at("alias"));
    const auto model=str(paired.at("model"));
    require(one_of(alias,{"qwen-fast-pair","qwen-quality-pair","qwen4-uncensored-pair","qwen4-gufo-pair"}),
            "unsupported Qwen profile");
    for(const auto* item:{&live,&greedy}){
        for(const auto* field:{"model","family","alias"})
            require(item->at(field)==paired.at(field),"different models");
    }
    const bool depth=alias=="qwen-fast-pair"||alias=="qwen-quality-pair";
    Result m;
    m.id=paired_settings::verify(paired).id;
    m.model=model;
    m.fixed_rng=fixed_report;
    m.greedy_count=count(zero.at("all").at("requests"));
    m.greedy_passed=count(zero.at("all").at("a").at("passed"));
    require(m.greedy_count==56,"incomplete greedy control");
    if(depth){
        const auto study=drafts::verify_depth(extra);
        require(study.id==m.id && extra.at("runs").at(0).at("seed")==zero.at("input_sets").at(0),
                "different depth suite");
        const auto& group=study.at("all");
        require(group.n==7,"missing depth results");
        m.greedy_count+=group.n;
        m.greedy_passed+=group.ok;
    }else require(extra.is_null(),"extra study for a cached profile");

    const auto& open=live.at("runs");
    require(live.size()==4 && open.is_array() && open.size()==2,"expected two live runs");
    for(int i=0;i<2;++i){
        const auto& trial=open.at(i);
        const auto& pin=paired.at("runs").at(i);
        require(trial.size()==3 && trial.at("seed")==pin.at("seed") && trial.at("order")==pin.at("order"),
                "wrong sample order or input set");
        const auto& obs=trial.at("samples");
        require(obs.is_array() && obs.size()==26,"incomplete live run");
        for(size_t j=0;j<obs.size();++j){
            const auto& source=pin.at("samples").at(j);
            const auto& row=obs.at(j);
            require(row.size()==6,"unexpected sample fields");
            for(const auto* field:{"task","group","request","prompt"})
                require(row.at(field)==source.at(field),"different input between studies");
            const auto task=str(row.at("task"));
            const auto prefix=task.substr(0,1);
            const auto prompt=count(row.at("prompt"));
            const auto& a=row.at("base");
            const auto& b=row.at("patch");
            const auto ceiling=one_of(prefix,{"D","L","H"})?u64(2048):[&]{
                Suite suite;
                auto exercise=fixed_task(suite,alias,"qwen",task.substr(2),unsigned(count(trial.at("seed"))));
                return count(exercise.spec.at("body").at("max_tokens"));
            }();
            paired_settings::check_response(a,b,alias,prompt,ceiling,task,prefix=="R");
            for(const auto& key:{Text("all"),prefix})
                m.independent[key].push(compare::archived_record(a,prompt),compare::archived_record(b,prompt));
            if(one_of(task,{"D_en_sky","D_ts_queue"})){
                require(source.at("group")=="free","wrong open response category");
                const auto& text=source.at("base");
                if(text.at("finish")=="length"){
                    require(count(text.at("tokens"))==ceiling,"unexpected output cap");
                    ++m.open_caps;
                }
            }else{
                require(source.at("group")!="free","unclassified open request");
                m.measured_passes+=source.at("base").at("ok").get<bool>();
            }
            if(prefix=="D"){
                const auto x=compare::archived_record(source.at("base"),prompt);
                const auto y=compare::archived_record(source.at("patch"),prompt);
                m.cuts[i?"BA":"AB"].push(x,y);
                m.cuts[one_of(task,{"D_en_sky","D_ts_queue"})?"open":"structured"].push(x,y);
                if(x.ok && y.ok)m.cuts["successful"].push(x,y);
            }
        }
    }
    require(m.independent.at("all").count==52 && m.independent.at("R").same==4 &&
            m.cuts.at("open").count==4 && m.cuts.at("structured").count==28,"incomplete live groups");
    return m;
}
inline Results load(){
    auto home=root()/"experiments/sampled-rows";
    Results list;
    for(View id:{"flash-q2","flash-q4","a3b","uncensored"}){
        auto path=Text(id)+".json";
        if(!fs::exists(home/"sampling"/path))continue;
        auto depth=home/"depth"/path;
        auto m=verify(json(home/"sampling"/path),json(home/"live"/path),json(home/"results"/path),
                      fs::exists(depth)?json(depth):Json(nullptr));
        require(m.id==id,"wrong measurement file");
        list.push_back(std::move(m));
    }
    require(!list.empty(),"missing sampled results");
    return list;
}
inline Text num(double x,bool ru,int precision=2){
    Text s=fixed(x,precision);
    if(ru)std::replace(s.begin(),s.end(),'.',',');
    return s;
}
inline Text unit(double x,bool ru){
    return (x>.005?"+":Text{})+num(x,ru)+"%";
}
inline Text table(const Results& list,bool ru){
    auto tr=[ru](View en,View local){return Text(ru?local:en);};
    Text s=tr("| Model | Input | Matched | Passed | A → B, s | Change | Engine, tok/s |",
              "| Модель | Запросы | Совпало | Верно | A → B, с | Изменение | Движок, ток/с |");
    s+="\n| :-- | :-- | --: | --: | --: | --: | --: |\n";
    for(const auto& m:list){
        auto add=[&](Text name,const Json& q){
            const auto& a=q.at("a");
            const auto& b=q.at("b");
            auto pair=[&](const char* k){return num(real(a.at(k)),ru)+" → "+num(real(b.at(k)),ru);};
            s+="| "+m.model+" | "+name+" | "+q.at("same_response").dump()+"/"+q.at("requests").dump()+
               " | "+a.at("passed").dump()+" | "+pair("wall_s")+" | "+unit(real(q.at("wall_change_pct")),ru)+
               " | "+pair("decode_tps")+" |\n";
        };
        add(tr("All","Все"),m.fixed_rng.at("all"));
        for(auto mode:{"D","L","H","T","R"})add(mode,m.fixed_rng.at("modes").at(mode));
        for(auto key:{"AB","BA","structured","open","successful"}) {
            if(!m.cuts.contains(key))continue;
            Text label=key;
            if(label=="structured")label=tr("structured","структура");
            else if(label=="open")label=tr("open","свободные");
            else if(label=="successful")label=tr("passed only","верные");
            add("D · "+label,m.cuts.at(key).report());
        }
    }
    s+="\n"+tr("### Timing uncertainty and output limits","### Разброс времени и предел длины")+"\n\n";
    s+=tr("The 95% intervals cover changes in elapsed time and engine speed across the 52 matched pairs. We resample task groups on this machine pair. For the four open responses, the test only checks for nonempty text without a tool call. It does not evaluate the prose or execute TypeScript. Reaching the output cap can leave an incomplete answer. The other 48 checks are reported separately.",
          "Интервалы 95% относятся к изменению общего времени и скорости движка на 52 парах. Выборки повторно составлены по группам заданий на этих двух станциях. На четырёх свободных ответах проверяем только наличие текста без вызова инструмента. Смысл текста не оцениваем, TypeScript не запускаем. При достижении лимита ответ может оборваться. Остальные 48 проверок показаны отдельно.");
    s+="\n\n"+tr("| Model | Elapsed time, 95% | Decode speed, 95% | Other checks passed | Open responses at limit |",
                    "| Модель | Время, 95% | Скорость генерации, 95% | Пройдено других проверок | Свободных ответов на лимите |");
    s+="\n| :-- | --: | --: | --: | --: |\n";
    for(const auto& m:list){
        auto band=[&](View name){
            const auto& bounds=m.fixed_rng.at("bootstrap_95").at(Text(name));
            const double lo=real(bounds.at(0)),hi=real(bounds.at(1));
            require(lo<=hi,"inverted timing interval");
            return unit(lo,ru)+" … "+unit(hi,ru);
        };
        s+="| "+m.model+" | "+band("wall_change_pct")+" | "+band("decode_change_pct")+" | "+
            std::to_string(m.measured_passes)+"/48 | "+std::to_string(m.open_caps)+"/4 |\n";
    }
    s+="\n"+tr("### Stock random initialization","### Обычная инициализация генератора")+"\n\n";
    s+=tr("| Model | Mode | Requests | Identical | Passed A → B | Lost | Gained | Output tokens A → B | Greedy, identical | Greedy, passed |",
          "| Модель | Режим | Запросов | Совпало | Верно A → B | Потеряно | Добавилось | Токенов A → B | При T=0 совпало | При T=0 верно |");
    s+="\n| :-- | :-- | --: | --: | --: | --: | --: | --: | --: | --: |\n";
    for(const auto& m:list)for(Text mode:{"all","D","L","H","T","R"}){
        const auto q=m.independent.at(mode).report();
        auto pair=[&](const char* k){return q.at("a").at(k).dump()+" → "+q.at("b").at(k).dump();};
        s+="| "+m.model+" | "+(mode=="all"?tr("All","Все"):mode)+" | "+q.at("requests").dump()+" | "+
           q.at("same_response").dump()+" | "+pair("passed")+" | "+q.at("lost").dump()+" | "+q.at("fixed").dump()+
           " | "+pair("tokens")+" | "+(mode=="all"?std::to_string(m.greedy_count)+" | "+
           std::to_string(m.greedy_passed):"— | —")+" |\n";
    }
    return s;
}
} // namespace st::sampled_rows
