// SPDX-License-Identifier: MIT
#pragma once
#include "modes.hpp"
#include "distinct.hpp"
namespace st::sampled_rows {
using PairedEdits=std::map<Text,compare::Paired>;
inline std::vector<std::pair<unsigned,Text>> edit_plan(unsigned round){
    require(round<=1,"invalid edit round");
    std::vector<std::pair<unsigned,Text>> out;
    for(unsigned order:{0u,1u}){
        unsigned index=0;
        for(unsigned j=0;j<20;++j){
            if(j%5==3){out.emplace_back(order?4729u:2933u,"D_patch");continue;}
            const auto part=order?31-index:index;
            const auto seed=12019+113*(part+32*round);
            out.emplace_back(seed,order?"D_rename":"D_patch");
            out.emplace_back(seed,order?"D_patch":"D_rename");
            ++index;
        }
        require(index==16,"wrong number of edits");
    }
    return out;
}
inline PairedEdits followup(const Json& doc,const Text& alias,unsigned round) {
    require(doc.size()==3 && str(doc.at("alias"))==alias && count(doc.at("round"))==round,
            "wrong edit study");
    const auto plan=edit_plan(round);
    const auto& data=doc.at("exercises");
    require(data.is_array() && data.size()==plan.size(),"incomplete edits");
    Suite suite;
    PairedEdits results;
    std::set<Text> inputs;
    for(size_t i=0;i<plan.size();++i){
        const auto& [seed,task]=plan.at(i);
        const auto& row=data.at(i);
        auto test=fixed_task(suite,alias,"qwen",task.substr(2),seed);
        sample_mode(test.spec,'D',seed,false);
        const auto& body=test.spec.at("body");
        const auto input=sha256(body.dump());
        const auto prompt=count(row.at("prompt"));
        require(row.size()==7 && str(row.at("task"))==task && count(row.at("seed"))==seed &&
                row.at("group")==test.group && row.at("request")==input && prompt,
                "wrong edit input");
        inputs.insert(input);
        const auto& a=row.at("base");
        const auto& b=row.at("patch");
        const auto ceiling=count(body.at("max_tokens"));
        paired_settings::check_response(a,b,alias,prompt,ceiling,task,false);
        const auto x=compare::archived_record(a,prompt);
        const auto y=compare::archived_record(b,prompt);
        const auto section=seed<12019?Text("repeat"):task;
        for(const auto& id:{Text("all"),section,Text(i<36?"AB":"BA")})results[id].push(x,y);
    }
    require(inputs.size()==66 && results.at("all").count==72 && results.at("repeat").count==8 &&
            results.at("D_patch").count==32 && results.at("D_rename").count==32,"edit coverage");
    return results;
}
inline Text checks(const Results& models,bool ru) {
    Text out;
    for(const auto& model:models)for(unsigned j:{0u,1u}){
        auto path=root()/"experiments/sampled-rows/edits"/(model.id+"-"+std::to_string(j)+".json");
        if(!fs::exists(path))continue;
        const auto src=json(path);
        const auto alias=src.at("alias").get<Text>();
        const auto paired=json(root()/"experiments/sampled-rows/sampling"/(model.id+".json"));
        require(paired.at("alias")==alias,"different edit model");
        const auto scores=followup(src,alias,j);
        if(out.empty()){
            out=ru?"| Модель | Серия | Подгруппа | Пар | Совпало | Верно A → B | Потеряно | Добавилось |\n":
                   "| Model | Round | Group | Pairs | Identical | Passed A → B | Lost | Gained |\n";
            out+="| :-- | --: | :-- | --: | --: | --: | --: | --: |\n";
        }
        for(const auto key:{"all","D_patch","D_rename","repeat","AB","BA"}){
            const auto& p=scores.at(key);
            out+="| "+model.model+" | "+std::to_string(j+1)+" | "+key+" | "+std::to_string(p.count)+
                " | "+std::to_string(p.same)+" | "+std::to_string(p.a.passed)+" → "+std::to_string(p.b.passed)+
                " | "+std::to_string(p.lost)+" | "+std::to_string(p.fixed)+" |\n";
        }
    }
    return out;
}
// Pool all independently initialized calls, then give repeated requests
// one vote. The caller has already checked each input and response pair.
inline strix_distinct::Report distinct_calls(const Result& model) {
    std::vector<strix_distinct::Observation> calls;
    auto add=[&](const Json& row,int order){
        const auto prompt=count(row.at("prompt"));
        const auto a=compare::archived_record(row.at("base"),prompt);
        const auto b=compare::archived_record(row.at("patch"),prompt);
        require(a.cached==b.cached,"different reuse in pooled inputs");
        calls.push_back({str(row.at("request")),str(row.at("task")),{a.ok,b.ok},a.same(b),order});
    };
    const auto base=root()/"experiments/sampled-rows";
    const auto live=json(base/"live"/(model.id+".json"));
    for(const auto& block:live.at("runs")){
        const int order=block.at("order")=="AB"?0:1;
        for(const auto& row:block.at("samples"))add(row,order);
    }
    for(unsigned i:{0u,1u}){
        const auto data=json(base/"edits"/(model.id+"-"+std::to_string(i)+".json"));
        require(data.at("alias")==live.at("alias"),"different profile in follow-up");
        const auto inputs=followup(data,str(live.at("alias")),i);
        require(inputs.at("all").count==72,"missing edits");
        size_t pos=0;
        for(const auto& row:data.at("exercises"))add(row,pos++<36?0:1);
    }
    const auto report=strix_distinct::compare(calls);
    require(report.all.n==196 && report.orders[0].n==98 && report.orders[1].n==98 &&
            report.groups==174 && report.max_count==9,"unexpected input multiplicity");
    return report;
}
// Check the precise expected bytes for the public key-renaming probes.
// An unmatched digest means "other". Never infer an answer from the grade.
enum class Form : unsigned { raw, fenced, other };
inline Text edit_target(const Suite& suite,const Text& alias,const Text& task,unsigned seed){
    require(task=="D_patch"||task=="D_rename","unexpected format probe");
    const auto test=fixed_task(suite,alias,"qwen",task.substr(2),seed);
    const auto& body=test.spec.at("body");
    const Text request=str(body.at("messages").at(0).at("content"));
    const auto pos=request.find('\n');
    require(pos!=Text::npos,"missing record");
    const auto src=Json::parse(request.substr(pos+1));
    require(src.is_object()&&src.size()==6,"wrong record shape");
    Json expected=Json::object();
    for(const auto& [key,v]:src.items()){
        require(key.starts_with("pending/"),"unexpected key");
        expected["resolved/"+key.substr(8)]=v;
    }
    return expected.dump();
}
inline Form classify_edit(const Text& expected,const Json& res){
    const auto digest=str(res.at("sha256"));
    if(digest==sha256(expected)){
        require(res.at("ok")==true && res.at("finish")=="stop" && count(res.at("calls"))==0,
                "unexpected grade for the exact object");
        return Form::raw;
    }
    if(digest==sha256("```json\n"+expected+"\n```")||digest==sha256("```\n"+expected+"\n```")){
        require(res.at("ok")==false && count(res.at("calls"))==0,"a fenced object cannot pass");
        return Form::fenced;
    }
    return Form::other;
}
struct FormatCount {
    unsigned n=0;
    std::array<unsigned,2> raw{},fenced{},other{};
};
inline std::map<Text,FormatCount> formats(const Result& model){
    const auto dir=root()/"experiments/sampled-rows";
    const auto live=json(dir/"live"/(model.id+".json"));
    const Text alias=str(live.at("alias"));
    Suite suite;
    std::map<Text,FormatCount> out;
    auto visit=[&](const Json& row,const Json& id){
        const Text task=str(row.at("task"));
        if(task!="D_patch"&&task!="D_rename")return;
        const auto seed=count(id);
        require(seed<=UINT32_MAX,"invalid edit seed");
        const auto expected=edit_target(suite,alias,task,static_cast<unsigned>(seed));
        auto& group=out[task];
        ++group.n;
        for(size_t j=0;j<2;++j){
            switch(classify_edit(expected,row.at(j?"patch":"base"))){
                case Form::raw: ++group.raw[j];break;
                case Form::fenced: ++group.fenced[j];break;
                case Form::other: ++group.other[j];break;
            }
        }
    };
    for(const auto& block:live.at("runs"))
        for(const auto& row:block.at("samples"))visit(row,block.at("seed"));
    for(unsigned i:{0u,1u}){
        const auto data=json(dir/"edits"/(model.id+"-"+std::to_string(i)+".json"));
        require(data.at("alias")==alias,"edit profile mismatch");
        for(const auto& row:data.at("exercises"))visit(row,row.at("seed"));
    }
    require(out.size()==2 && out.at("D_patch").n==82 && out.at("D_rename").n==66,
            "incomplete format probes");
    return out;
}
inline Text format_table(const Results& models,bool ru){
    Text out=ru?"\n### Формат ответов\n\n":"\n### Response format\n\n";
    out+=ru?"На 148 правках JSON из этих 196 пар проверяем SHA-256 ожидаемого объекта и его вариантов в блоке кода Markdown. Формулировка задания требует чистый JSON. Ответы в блоке кода по-прежнему считаются ошибками. В последнем столбце учтены все остальные хеши, включая возможные отличия в пробелах.\n\n":
            "For 148 JSON edits from these 196 pairs we check SHA-256 against the expected object and its Markdown code block variants. The request asks for JSON alone. Fenced responses still fail. The final column includes every other digest, including possible whitespace differences.\n\n";
    out+=ru?"| Модель | Задание | Пар | Чистый JSON A → B | В Markdown A → B | Другие A → B |\n":
            "| Model | Task | Pairs | Raw JSON A → B | Fenced A → B | Other A → B |\n";
    out+="| :-- | :-- | --: | --: | --: | --: |\n";
    auto both=[](const auto& a){return std::to_string(a[0])+" → "+std::to_string(a[1]);};
    for(const auto& model:models)for(const auto& [key,g]:formats(model))
        out+="| "+model.model+" | "+key+" | "+std::to_string(g.n)+" | "+both(g.raw)+
             " | "+both(g.fenced)+" | "+both(g.other)+" |\n";
    return out;
}
inline Text brief(const Results& models,bool ru) {
    Text s=ru?"**[Семплирование Qwen](experiments/sampled-rows/README.ru.md)** · Время на 52 парах с одинаковыми ответами. Качество проверили отдельно на 196 парах с обычным случайным стартом.\n":
              "**[Qwen sampling](experiments/sampled-rows/README.md)** · Elapsed time across 52 pairs with matching outputs. A separate set of 196 pairs with default random starts checks quality.\n";
    for(const auto& model:models){
        const auto& group=model.fixed_rng.at("all");
        const auto score=distinct_calls(model).all;
        auto seconds=[&](View key){return num(real(group.at(Text(key)).at("wall_s")),ru);};
        s+="\n- "+model.model+" · **"+seconds("a")+" → "+seconds("b")+(ru?" с** (":" s** (")+
            unit(real(group.at("wall_change_pct")),ru)+")"+(ru?" · верно ":" · passed ")+
            std::to_string(score.good[0])+" → "+std::to_string(score.good[1])+(ru?" из ":" of ")+
            std::to_string(score.n)+".";
    }
    return s+"\n";
}
inline Text pooled(const Results& models,bool ru) {
    Text out=ru?"| Модель | Пар | Совпало | Верно A → B | AB | BA | По входам, % | Разница, п. п. | Интервал 95%, п. п. |\n":
                "| Model | Pairs | Identical | Passed A → B | AB | BA | Per input, % | Change, pp | 95% interval, pp |\n";
    out+="| :-- | --: | --: | --: | --: | --: | --: | --: | --: |\n";
    for(const auto& m:models){
        const auto r=distinct_calls(m);
        const auto right=[](const strix_distinct::Totals& t){
            return std::to_string(t.good[0])+" → "+std::to_string(t.good[1]);
        };
        out+="| "+m.model+" | "+std::to_string(r.all.n)+" | "+std::to_string(r.all.matched)+
             " | "+right(r.all)+" | "+right(r.orders[0])+" | "+right(r.orders[1])+
             " | "+num(r.mean[0],ru,3)+" → "+num(r.mean[1],ru,3)+" | "+num(r.mean[1]-r.mean[0],ru,3)+
             " | "+num(r.lo,ru,3)+" … "+num(r.hi,ru,3)+" |\n";
    }
    return out+format_table(models,ru);
}
} // namespace st::sampled_rows
