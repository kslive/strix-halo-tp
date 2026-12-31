// SPDX-License-Identifier: MIT
#include "prompt_partition.hpp"
#include <random>
#include <sstream>

namespace st::partition {
void Timers::append(const Json& value) {
    auto read = [&](View k) {
        const auto v = real(value.at(Text(k)));
        require(v>0, "missing elapsed time");
        return v;
    };
    prompt+=read("prefill_ms")/1000;
    first+=read("first");
    full+=read("seconds");
    decode+=read("decode_ms")/1000;
}
void Timers::merge(const Timers& t) {
    prompt+=t.prompt; first+=t.first; full+=t.full; decode+=t.decode;
}
void Sample::append(const Json& row) {
    const auto& a=row.at("base");
    const auto& b=row.at("patch");
    base.append(a); patch.append(b);
    ++n;
    if(a.at("ok").get<bool>()) ++passed;
    if(real(b.at("prefill_ms")) < real(a.at("prefill_ms"))) ++wins;
}
void Sample::merge(const Sample& s) {
    n+=s.n; passed+=s.passed; wins+=s.wins;
    base.merge(s.base); patch.merge(s.patch);
}
Timers Sample::saving() const {
    auto fraction=[](double a,double b) {
        require(a>0 && b>0,"empty group");
        return 100*(1-b/a);
    };
    return {fraction(base.prompt,patch.prompt), fraction(base.first,patch.first),
            fraction(base.full,patch.full),fraction(base.decode,patch.decode)};
}

Trial compare(const Json& responses,const Json& longer,unsigned min_rows) {
    auto validated=schedule::compare(responses,longer);
    require(validated.primary.id=="glm", "not a GLM-5.3 comparison");
    require(min_rows==64 || min_rows==128 || min_rows==256 || min_rows==512,"unsupported threshold");
    Trial result;
    std::map<Text,Sample> tasks;
    auto collect=[&](const Json& data,bool extra) {
        for(const auto& block : data.at("runs")) {
            for(const auto& row : block.at("samples")) {
                result.rows["all"].append(row);
                if(extra) {
                    result.rows["depth"].append(row);
                    continue;
                }
                result.rows["main"].append(row);
                const auto order=str(block.at("order"));
                result.rows[order].append(row);
                const auto key=str(row.at("task"));
                tasks[key].append(row);
                if(row.at("base").at("ok").get<bool>()) result.rows["passed"].append(row);
                const auto n=count(row.at("prompt"));
                require(n>2 && n<=1048576, "invalid GLM prompt length");
                // Two trailing positions are processed outside the body of this prefill.
                const auto tail=(n-2)%4096;
                const bool changed=tail>=min_rows && tail%512!=0;
                result.rows[changed ? "split" : "rest"].append(row);
                if(changed) {
                    result.rows[order+"-split"].append(row);
                    result.rows[n>4096 ? "long" : "short"].append(row);
                }
            }
        }
    };
    collect(responses,false);
    collect(longer,true);
    require(tasks.size()==28 && result.at("main").n==56 && result.at("all").n==63,"missing inputs");
    std::vector<Sample> groups;
    for(const auto& [key,v] : tasks) {
        require(v.n==2 && !key.empty(),"unpaired observation");
        groups.push_back(v);
    }

    std::mt19937 rng(76112);
    constexpr size_t reps=10000;
    std::vector<Timers> samples;
    samples.reserve(reps);
    for(size_t i=0;i<reps;++i) {
        Sample total;
        for(size_t j=0;j<groups.size();++j) {
            unsigned k;
            do k=static_cast<unsigned>(rng()&31u); while(k>=groups.size());
            total.merge(groups[k]);
        }
        samples.push_back(total.saving());
    }
    for(auto field : {&Timers::prompt,&Timers::first,&Timers::full,&Timers::decode}) {
        std::sort(samples.begin(),samples.end(),[&](const Timers& a,const Timers& b){return a.*field < b.*field;});
        result.lower.*field=samples[reps/40].*field;
        result.upper.*field=samples[reps-1-reps/40].*field;
    }
    return result;
}
void validate(const Trial& t) {
    for(auto key:{"AB","BA","main","passed","all"}) {
        const auto s=t.at(key).saving();
        require(s.prompt>0 && s.first>0 && s.full>0,"no consistent benefit on "+Text(key));
    }
    for(auto key:{"AB-split","BA-split"}) {
        const auto& group=t.at(key);
        require(group.n && 2*group.wins>group.n && group.saving().prompt>0,"no benefit on affected shapes");
    }
    require(t.lower.prompt>0 && t.lower.first>0, "uncertain prefill result");
}
Text table(const Trial& t,bool ru) {
    auto num=[ru](double x){
        auto v=fixed(x,2);
        if(ru) std::replace(v.begin(),v.end(),'.',',');
        return v;
    };
    auto times=[&](double a,double b){return " | "+num(a)+" → "+num(b);};
    auto counts=[](const Sample& s){return std::to_string(s.passed)+"/"+std::to_string(s.n);};
    auto pct=[&](double x){return num(x)+"%";};
    auto ci=[&](double a,double b){return "["+pct(a)+" … "+pct(b)+"]";};
    std::ostringstream s;
    s << (ru ? "| Запросы | Пройдено | Ввод, с | До первого события, с | Полный ответ, с |"
             : "| Requests | Passed | Prefill, s | To first event, s | End to end, s |")
      << "\n|---|---:|---:|---:|---:|\n";
    auto row=[&](Text name,Text key){
        if(!t.rows.contains(key))return;
        const auto& v=t.at(key);
        const auto& a=v.base;const auto& b=v.patch;
        s<<"| "<<name<<" | "<<counts(v)<<times(a.prompt,b.prompt)<<times(a.first,b.first)
          <<times(a.full,b.full)<<" |\n";
    };
    row("A → B","AB");row("B → A","BA");
    row(ru?"Основные":"Main","main");
    row(ru?"Только пройденные":"Passing only","passed");
    row(ru?"Изменённые блоки":"Changed blocks","split");
    row(ru?"Прежний путь":"Unchanged path","rest");
    row(ru?"Дополнительные":"Additional","depth");
    row(ru?"Все":"All","all");
    auto delta=t.at("main").saving();
    s << (ru?"\nСокращение времени на 56 основных запросах с 95%-м интервалом по задачам. Ввод "
             :"\nTime saved on the 56 main requests with 95% intervals by task. Prefill ")
      << pct(delta.prompt)<<" "<<ci(t.lower.prompt,t.upper.prompt)
      << (ru?", до первого события ":", first event ")<<pct(delta.first)<<" "<<ci(t.lower.first,t.upper.first)
      << (ru?", полный ответ ":", end to end ")<<pct(delta.full)<<" "<<ci(t.lower.full,t.upper.full)<<".\n";
    return s.str();
}
} // namespace st::partition
