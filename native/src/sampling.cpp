// SPDX-License-Identifier: MIT
#include "sampling.hpp"
#include <cstdint>

namespace st::pages {
namespace {
// Explicit inventories keep local paths, raw model output and extra fields out
// of published data. A negative option means the HTTP field was absent.
struct Setting {
    View group,variant;
    u64 width,ahead;
    View draw;
    int temperature,seed;
    bool grades;
};
constexpr Setting settings[]{
    {"greedy","base",0,0,"stock",0,104729,true},
    {"greedy","tuned",2,4,"stock",0,104729,true},
    {"api","base",0,0,"stock",-1,104729,false},
    {"api","width",2,0,"stock",-1,104729,false},
    {"api","explicit",2,0,"stock",1,104729,false},
    {"draw","position",2,0,"position",-1,104729,false},
    {"draw","narrow",0,0,"position",-1,104729,false},
    {"draw","direct",2,0,"direct",-1,104729,false},
    {"server","base",0,0,"stock",-1,104729,true},
    {"server","tuned",2,4,"stock",-1,104729,true},
    {"agree","base",0,0,"stock",-1,104729,true},
    {"agree","tuned",2,4,"stock",-1,104729,true},
    {"random","base",0,0,"stock",-1,-1,true},
    {"random","tuned",2,4,"stock",-1,-1,true},
    {"batch","base",2,4,"stock",-1,104729,false},
    {"batch","all",2,4,"stock",-1,104729,false},
    {"batch","cap-three",2,4,"stock",-1,104729,false},
    {"batch","from-three",2,4,"stock",-1,104729,false},
    {"batch","from-four",2,4,"stock",-1,104729,false},
    {"mass","base",2,4,"stock",-1,104729,false},
    {"mass","low",2,4,"stock",-1,104729,false},
    {"mass","medium-low",2,4,"stock",-1,104729,false},
    {"mass","medium",2,4,"stock",-1,104729,false},
    {"mass","strict",2,4,"stock",-1,104729,false},
    {"mass","high",2,4,"stock",-1,104729,false},
    {"mass","all",2,4,"stock",-1,104729,false},
    {"mass","rising",2,4,"stock",-1,104729,false},
    {"repeat","base",2,4,"stock",-1,104729,true},
    {"repeat","rising",2,4,"stock",-1,104729,true},
    {"seed-a","base",2,4,"stock",-1,31337,false},
    {"seed-a","rising",2,4,"stock",-1,31337,false},
    {"seed-b","base",2,4,"stock",-1,424242,false},
    {"seed-b","rising",2,4,"stock",-1,424242,false},
    {"seed-c","base",2,4,"stock",-1,999983,false},
    {"seed-c","rising",2,4,"stock",-1,999983,false},
    {"seed-d","base",2,4,"stock",-1,1234567,false},
    {"seed-d","rising",2,4,"stock",-1,1234567,false},
    {"chat-a","tuned",2,4,"stock",-1,-1,false},
    {"chat-b","tuned",2,4,"stock",-1,-1,false},
};
const Words streams{"py_cache","en_sky","ts_queue","en_shop","ru_rail","go_pool","en_city","rust_csv","en_clock","ru_weather"};
constexpr u64 prompts[]{39,37,39,42,55,41,40,45,40,57};
constexpr View smoke[]{"calc","tool","caps","schema"};
constexpr u64 smoke_lengths[]{42,308,33,35};
constexpr u64 questions[]{41,26,42,34,29,33,45,67,46,40,59,46,42,32,43,50,48,45,40,48,61,40,48,55};
bool field(const Json& x,int expected) {
    return expected<0?x.is_null():count(x)==static_cast<u64>(expected);
}
void check_edges(const Json& rows) {
    constexpr u64 lengths[]{1,2,6,7},seeds[]{104729,1,7,87654321};
    require(rows.is_array() && rows.size()==72,"incomplete edge suite");
    for(size_t i=0;i<rows.size();++i) {
        const auto& row=rows[i];
        const size_t j=i<64?(i%16)/2:i-64;
        require(row.is_array() && row.size()==11 && str(row[0])==(j%2?"en_sky":"spot_01") &&
                count(row[1])==(j%2?37:41) && count(row[2])==lengths[j/2] &&
                (i<64?count(row[3])==seeds[i/16]:row[3].is_null()) &&
                field(row[4],i<64 && i%2?1:-1),"unexpected edge probe");
        const auto n=count(row[5]);
        const auto first=real(row[6]),last=real(row[7]),elapsed=real(row[8]);
        const auto finish=str(row[9]);
        require(n>0 && n<=lengths[j/2] && first>0 && last>=first && last<=elapsed && elapsed<600 &&
                (n!=1 || last==first) && is_hash(str(row[10]),64) &&
                (finish=="stop" || (finish=="length" && n==lengths[j/2])),"invalid edge reply");
        if(i<64 && i%2) {
            const auto& prev=rows[i-1];
            require(count(prev[5])==n && str(prev[9])==finish && str(prev[10])==str(row[10]),"edge mismatch");
        }
    }
}
struct Rate {
    double seconds{};
    u64 gaps{};
    void add(double elapsed,u64 tokens) { seconds+=elapsed; gaps+=tokens-1; }
    double pooled() const { return static_cast<double>(gaps)/seconds; }
};
struct Run {
    std::array<Rate,3> rates{};
    std::vector<double> speed,first;
    std::array<u64,3> passed{};
};
void read_speed(const Json& rows,Run& run,bool reverse) {
    require(rows.is_array() && rows.size()==streams.size(),"incomplete request suite");
    std::set<Text> seen;
    for(size_t i=0;i<rows.size();++i) {
        const auto& row=rows[i];
        const auto index=reverse?streams.size()-1-i:i;
        require(row.is_array() && row.size()==7 && str(row[0])==streams[index] && count(row[1])==prompts[index],
                "unexpected streaming task");
        const auto n=count(row[2]);
        const double a=real(row[3]),b=real(row[4]);
        const auto hash=str(row[5]),reason=str(row[6]);
        require(n>=2 && n<=320 && a>0 && b>a && b<600 && is_hash(hash,64) && seen.insert(hash).second &&
                (reason=="stop" || (reason=="length" && n==320)),"invalid stream");
        run.first.push_back(a*1000);
        run.speed.push_back(static_cast<double>(n-1)/(b-a));
        run.rates[0].add(b-a,n);
        const auto& key=streams[index];
        run.rates[key.starts_with("en_")||key.starts_with("ru_")?2:1].add(b-a,n);
    }
}
void read_checks(const Json& rows,Run& run,bool grades) {
    require(rows.is_array() && rows.size()==(grades?52:0),"incomplete grade suite");
    for(size_t i=0;i<rows.size();++i) {
        const size_t group=i<4?0:i<28?1:2;
        const size_t q=i<4?i:(i-4)%24;
        const Text task=group==0 ? Text(smoke[q]) :
            Text(group==1?"spot_":"think_spot_")+(q<9?"0":"")+std::to_string(q+1);
        const u64 input=group==0?smoke_lengths[q]:questions[q]+(group==2?26:0);
        const u64 limit=group==0?256:group==1?112:1024;
        const auto& row=rows[i];
        require(row.is_array() && row.size()==6 && str(row[0])==task &&
                count(row[1])==input && is_hash(str(row[4]),64) && row[5].is_boolean(),
                "invalid grade");
        const auto n=count(row[2]);
        const auto finish=str(row[3]);
        require(n>0 && n<=limit && (finish=="stop" || (finish=="length" && n==limit) ||
                (finish=="tool_calls" && task=="tool")),"invalid grade finish");
        run.passed[group]+=row[5].get<bool>();
    }
}
size_t same(const Json& a,const Json& b,size_t column,bool varying_draws=false) {
    require(a.size()==b.size(),"uneven sampling comparison");
    size_t matches=0;
    for(size_t i=0;i<a.size();++i) {
        if(str(a[i][column])!=str(b[i][column]))continue;
        // The digest covers visible content and tool calls only. Changing the seed or the draft policy
        // can change the hidden reasoning length for the same final answer.
        const bool varying_reasoning=varying_draws && column==4 && i>=28;
        require((varying_reasoning || count(a[i][2])==count(b[i][2])) && a[i].back()==b[i].back() &&
                (column!=4 || str(a[i][3])==str(b[i][3])),"conflicting repeat");
        ++matches;
    }
    return matches;
}
// Compare only the four fresh seeds. Resample whole tasks so four seeds
// on the same request are never treated as four independent prompts.
Text seed_report(const Json& groups,bool ru) {
    using Pair=std::array<Rate,2>;
    std::vector<Pair> tasks(streams.size());
    Pair all{};
    size_t pairs=0,wins=0,matched=0;
    for(const auto& block:groups) {
        const auto label=str(block.at("group"));
        if(!label.starts_with("seed-"))continue;
        const auto& runs=block.at("runs");
        require(runs.size()==2,"seed pair");
        const auto& a=runs.at(0).at("streams");
        const auto& b=runs.at(1).at("streams");
        matched+=same(a,b,5);
        for(size_t i=0;i<a.size();++i) {
            const auto idx=(label=="seed-b" || label=="seed-d")?streams.size()-1-i:i;
            Pair pair{};
            for(size_t side=0;side<2;++side) {
                const auto& row=side?b[i]:a[i];
                require(str(row[0])==streams.at(idx),"seed task");
                const auto dt=real(row[4])-real(row[3]);
                const auto n=count(row[2]);
                pair[side].add(dt,n);
                tasks[idx][side].add(dt,n);
                all[side].add(dt,n);
            }
            wins+=pair[1].pooled()>pair[0].pooled();
            ++pairs;
        }
    }
    require(pairs==40,"incomplete held-out seeds");
    auto change=[](const Pair& p){return (p[1].pooled()/p[0].pooled()-1)*100;};
    size_t faster=0;
    for(const auto& p:tasks)faster+=change(p)>0;
    std::uint32_t state=43;
    std::array<double,20000> draws{};
    for(auto& d:draws) {
        Pair sum{};
        for(size_t i=0;i<tasks.size();++i) {
            state=1664525u*state+1013904223u;
            const auto& p=tasks[(static_cast<u64>(state)*tasks.size())>>32];
            for(size_t side=0;side<2;++side) {
                sum[side].gaps+=p[side].gaps;
                sum[side].seconds+=p[side].seconds;
            }
        }
        d=change(sum);
    }
    std::sort(draws.begin(),draws.end());
    std::ostringstream s;
    s<<tr(ru,"**Draft filter, four fresh seeds on the same ten prompts.** Fixed 60% → rising threshold (mode 7). ",
             "**Фильтр черновика, четыре новых seed на тех же десяти запросах.** Порог 60% → растущий порог (режим 7). ")
     <<fmt(all[0].pooled(),ru)<<" → "<<fmt(all[1].pooled(),ru)
     <<tr(ru," tok/s pooled. Change "," ток/с по общему времени. Изменение ")
     <<fmt(change(all),ru)<<"%."
     <<tr(ru," The candidate won "," Вариант выиграл ")
     <<wins<<tr(ru,"/40 pairs and ","/40 пар и ")<<faster
     <<tr(ru,"/10 tasks. Matching outputs ","/10 заданий. Совпало ответов ")
     <<matched<<"/40.\n\n"
     <<tr(ru,"The 95% bootstrap interval for the change runs from ",
             "95%-й бутстреп-интервал изменения скорости от ")
     <<fmt(draws[499],ru)<<tr(ru,"% to ","% до ")<<fmt(draws[19499],ru)
     <<tr(ru,"%. Each of 20,000 draws resamples ten tasks with replacement and keeps all four seeds together. The original seed is excluded.",
             "%. В каждой из 20 000 выборок берём с возвращением десять заданий и сохраняем все четыре seed вместе. Исходный seed исключён.");
    return s.str();
}
// The last two groups use the deployed router with no explicit sampling
// fields. Do not mix these answers into any fixed-seed comparison.
Text chat_report(const Json& groups,bool ru) {
    std::array<Rate,3> rates{};
    std::vector<double> speed;
    Json forward,reverse;
    for(const auto& block:groups) {
        const auto label=str(block.at("group"));
        if(label!="chat-a" && label!="chat-b")continue;
        const auto& runs=block.at("runs");
        require(runs.size()==1,"unexpected chat configuration");
        const auto& rows=runs.at(0).at("streams");
        if(label=="chat-a")forward=rows;
        else for(auto it=rows.rbegin();it!=rows.rend();++it)reverse.push_back(*it);
        for(const auto& row:rows) {
            const auto dt=real(row[4])-real(row[3]);
            const auto n=count(row[2]);
            const auto task=str(row[0]);
            rates[0].add(dt,n);
            rates[task.starts_with("en_") || task.starts_with("ru_")?2:1].add(dt,n);
            speed.push_back(static_cast<double>(n-1)/dt);
        }
    }
    require(speed.size()==20 && forward.size()==10 && reverse.size()==10,"missing live samples");
    const auto matched=same(forward,reverse,5);
    std::ostringstream s;
    s<<tr(ru,"**Deployed API, temperature and seed omitted.** Median ",
             "**Рабочий API без явных температуры и seed.** Медиана ")
     <<fmt(median(speed),ru)<<tr(ru," tok/s across 20 answers. Pooled ",
             " ток/с на 20 ответах. По суммарному времени ")
     <<fmt(rates[0].pooled(),ru)<<tr(ru," tok/s overall, "," ток/с в целом, ")
     <<fmt(rates[1].pooled(),ru)<<tr(ru," on code and "," на коде и ")
     <<fmt(rates[2].pooled(),ru)<<tr(ru," on prose. Matching outputs across both orders ",
             " на тексте. Совпало ответов в двух порядках ")
     <<matched<<"/10.";
    return s.str();
}
} // namespace

SamplingReport sampling(const Json& data,bool ru) {
    const Words columns{"task","input_tokens","output_tokens","first_s","last_s","digest","finish"};
    const Words grades{"task","input_tokens","output_tokens","finish","digest","passed"};
    const auto& groups=data.at("groups");
    const Words edge_cols{"task","input_tokens","limit","seed","temperature","output_tokens",
                          "first_s","last_s","total_s","finish","digest"};
    check_edges(data.at("edges"));
    require(data.size()==8 && data.at("edge_columns").get<Words>()==edge_cols && count(data.at("context"))==1048576 && count(data.at("output_limit"))==320 &&
            data.at("thinking").is_boolean() && !data.at("thinking").get<bool>() &&
            data.at("stream_columns").get<Words>()==columns && data.at("check_columns").get<Words>()==grades &&
            groups.is_array(),"unexpected sampling settings");

    SamplingReport result;
    std::ostringstream speed,checks;
    speed<<tr(ru,"| Test | Variant | Median | Pooled | Code | Prose | First, ms | Same |",
                 "| Тест | Режим | Медиана | Общая | Код | Текст | Старт, мс | Совпало |")
         <<"\n|---|---|---:|---:|---:|---:|---:|---:|";
    checks<<tr(ru,"| Test | Variant | Basics | Direct | Thinking | Same |",
                  "| Тест | Режим | Базовые | Сразу | С рассуждением | Совпало |")
          <<"\n|---|---|---:|---:|---:|---:|";
    size_t offset=0;
    for(const auto& block:groups) {
        const auto label=str(block.at("group"));
        const auto& runs=block.at("runs");
        require(block.size()==2 && runs.is_array() && !runs.empty() && offset<std::size(settings) &&
                settings[offset].group==label,"unexpected settings group");
        for(size_t i=0;i<runs.size();++i) {
            require(offset<std::size(settings),"extra run");
            const auto& s=settings[offset++];
            const auto& r=runs[i];
            require(r.size()==8 && label==s.group && str(r.at("variant"))==s.variant && count(r.at("width"))==s.width &&
                    count(r.at("ahead"))==s.ahead && str(r.at("draw"))==s.draw && field(r.at("temperature"),s.temperature) &&
                    field(r.at("seed"),s.seed),"wrong sampling policy");
            Run t;
            const auto& rows=r.at("streams");
            const auto& scores=r.at("checks");
            read_speed(rows,t,label=="random" || label=="repeat" || label=="seed-b" || label=="seed-d" || label=="chat-b");
            read_checks(scores,t,s.grades);
            if(label=="mass" && !i) {
                const auto& tuned=data.at("groups").at(3).at("runs").at(1);
                require(same(rows,tuned.at("streams"),5)==10,"changed draft control");
            }
            // The ROCm proposal collapses its leading mass to one at 0.70.
            // Both stricter cutoffs must therefore choose the same prefix.
            if(label=="mass" && s.variant=="high")
                require(same(rows,runs.at(4).at("streams"),5)==10,"point mass mismatch");
            if(label=="repeat") {
                const auto& candidates=data.at("groups").at(7).at("runs");
                bool found=false;
                for(const auto& candidate:candidates) {
                    if(str(candidate.at("variant"))!=s.variant)continue;
                    const auto& forward=candidate.at("streams");
                    Json reversed=Json::array();
                    for(auto it=forward.rbegin();it!=forward.rend();++it)reversed.push_back(*it);
                    found=same(rows,reversed,5)==10;
                    break;
                }
                require(found,"draft replay mismatch");
                if(!i) {
                    const auto& tuned=data.at("groups").at(3).at("runs").at(1);
                    require(same(scores,tuned.at("checks"),4)==52,"changed draft checks");
                }
            }
            const auto repeats=same(rows,runs[0].at("streams"),5);
            if(label=="api" || label=="draw" || label=="batch")require(repeats==10,"sampler control mismatch");
            speed<<"\n| "<<label<<" | "<<s.variant<<" | "<<fmt(median(t.speed),ru);
            for(const auto& rate:t.rates)speed<<" | "<<fmt(rate.pooled(),ru);
            speed<<" | "<<std::lround(median(t.first))<<" | "<<(i?std::to_string(repeats)+"/10":"—")<<" |";
            result.answers+=rows.size();
            if(s.grades) {
                const auto matched=same(scores,runs[0].at("checks"),4,
                                        i!=0 && (label=="random" || label=="repeat"));
                if(label=="greedy" || label=="server" || label=="agree")
                    require(repeats==10 && matched==52,"fixed-seed output mismatch");
                if(label=="agree") {
                    const auto& reference=data.at("groups").at(3).at("runs").at(i);
                    require(str(reference.at("variant"))==s.variant && same(rows,reference.at("streams"),5)==10 &&
                            same(scores,reference.at("checks"),4)==52,"preview output mismatch");
                }
                checks<<"\n| "<<label<<" | "<<s.variant<<" | "<<t.passed[0]<<"/4 | "<<t.passed[1]
                      <<"/24 | "<<t.passed[2]<<"/24 | "<<(i?std::to_string(matched)+"/52":"—")<<" |";
                result.graded+=scores.size();
            }
        }
        require(offset==std::size(settings) || settings[offset].group!=label,"split test group");
    }
    require(offset==std::size(settings),"missing test group");
    result.speeds=chat_report(groups,ru)+"\n\n"+seed_report(groups,ru)+
        "\n\n<details>\n<summary>"+Text(tr(ru,"Show all 39 measurements by test and variant",
                                             "Показать все 39 строк по тестам и режимам"))+
        "</summary>\n\n"+speed.str()+"\n\n</details>";
    result.checks=checks.str();
    return result;
}
} // namespace st::pages
