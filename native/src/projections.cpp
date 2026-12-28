// SPDX-License-Identifier: MIT
#include "projections.hpp"
#include "paired_times.hpp"
namespace st::pages {
namespace {
struct Times {
    std::vector<double> streams;
    double seconds{},tokens{};
    size_t over{};
    void add(double elapsed,double length) {
        const double rate=length/elapsed;
        tokens+=length;
        streams.push_back(rate);
        seconds+=elapsed;
        over+=rate>=50;
    }
    double pooled() const { return tokens/seconds; }
};
struct Pair {
    Times stock, tuned;
    size_t wins{};
    void add(double a,double b,double length=1023.) {
        stock.add(a,length);
        tuned.add(b,length);
        wins+=b<a;
    }
    double change() const { return 100*(tuned.pooled()/stock.pooled()-1); }
};
using Groups=std::array<Pair,3>;
const Words cases{"cpp_ring","ru_lake","ts_search","en_port","go_journal","en_sound",
                  "cpp_mesh","ru_city","sql_book","en_plan","js_diff","ru_garden"};
Groups parse_holdout(const Json& data,View control="default",View tuned="marginal",Text* note=nullptr,bool ru=false) {
    require(data.size()==8 && data.at("model")=="DeepSeek V4.1 Flash 1214" &&
            data.at("quantization")=="UD-Q2_K_XL" && count(data.at("context"))==1048576 &&
            count(data.at("output_limit"))==1024 && data.at("temperature")==0 &&
            data.at("thinking")==false,"invalid holdout settings");
    const auto& tasks=data.at("tasks");
    const auto& runs=data.at("runs");
    require(tasks.is_array() && tasks.size()==12 && runs.is_array() && runs.size()==4,
            "incomplete holdout");
    std::set<Text> inputs,outputs;
    for(size_t i=0;i<tasks.size();++i) {
        auto& t=tasks[i];
        require(t.size()==3 && str(t.at("task"))==cases[i] &&
                t.at("kind")==((i%2)?"prose":"code") && str(t.at("input")).size()>=160 &&
                inputs.insert(str(t.at("input"))).second,"changed prompt list");
    }
    std::array<std::array<double,12>,4> seconds{};
    for(size_t j=0;j<runs.size();++j) {
        const auto& batch=runs[j];
        const auto& rows=batch.at("rows");
        require(batch.size()==3 && str(batch.at("mode"))==((j==1||j==2)?tuned:control) &&
                batch.at("reverse")==(j>=2) && rows.is_array() && rows.size()==12,"wrong order");
        for(size_t i=0;i<12;++i) {
            const auto& t=rows[j>=2?11-i:i];
            const auto& first=runs[0].at("rows")[i];
            const double a=real(t.at("first_s")), b=real(t.at("last_s"));
            const auto id=str(t.at("digest"));
            require(t.size()==6 && str(t.at("task"))==cases[i] && a>0 && b>a &&
                    b<600 && count(t.at("input_tokens"))>0 &&
                    t.at("input_tokens")==first.at("input_tokens") &&
                    count(t.at("output_tokens"))==1024 && is_hash(id,64) &&
                    id==str(first.at("digest")),"non-comparable holdout answer");
            if(j==0) require(outputs.insert(id).second,"duplicate answer on independent tasks");
            seconds[j][i]=b-a;
        }
    }
    if(note) {
        paired_times::Clusters<12> grouped{};
        size_t both=0;
        for(size_t i=0;i<grouped.size();++i) {
            grouped[i]={seconds[0][i]+seconds[3][i],seconds[1][i]+seconds[2][i]};
            both+=seconds[0][i]>seconds[1][i]&&seconds[3][i]>seconds[2][i];
        }
        const auto bounds=paired_times::analyze(grouped);
        auto interval=fmt(bounds.lower,ru)+"% … "+fmt(bounds.upper,ru)+"%";
        *note="\n"+Text(tr(ru,"Faster in both orders on **","Выигрыш в обоих проходах на **"))+
              std::to_string(both)+Text(tr(ru," of 12** tasks. The 95% prompt bootstrap interval for the pooled change is **",
                                       " из 12** заданий. 95%-й интервал изменения общей скорости по заданиям составил **"))+
              interval+"**.\n";
    }
    Groups result{};
    for(size_t i=0;i<12;++i) {
        for(auto index:{size_t(0),1+i%2}) {
            result[index].add(seconds[0][i],seconds[1][i]);
            result[index].add(seconds[3][i],seconds[2][i]);
        }
    }
    return result;
}
View label(size_t g,bool ru) {
    if(g==0) return tr(ru,"All prompts","Все задания");
    return g==1?tr(ru,"Code","Код"):tr(ru,"Prose","Текст");
}
Text holdout_table(const Groups& groups,bool ru,bool comparison=false) {
    std::ostringstream s;
    s<<tr(ru,comparison?"| Tasks | Control | Variant | Change | Faster | At least 50¹ |":"| Tasks | Default | Adaptive | Change | Faster | At least 50¹ |",
              comparison?"| Задания | Контроль | Вариант | Изменение | Быстрее | От 50¹ |":"| Задания | Обычно | С настройкой | Прирост | Быстрее | От 50¹ |")
     <<"\n|:--|--:|--:|--:|--:|--:|\n";
    for(size_t i=0;i<groups.size();++i) {
        const auto& g=groups[i];
        s<<"| "<<label(i,ru)<<" | "<<fmt(g.stock.pooled(),ru)<<" | **"<<fmt(g.tuned.pooled(),ru)
         <<"** | "<<(g.change()>0?"+":"")<<fmt(g.change(),ru)<<"% | "<<g.wins<<"/"<<g.stock.streams.size()
         <<" | "<<g.stock.over<<" → "<<g.tuned.over<<" |\n";
    }
    return s.str();
}
Text holdout_chart(const Groups& groups,bool ru) {
    std::ostringstream s;
    auto title=tr(ru,"DeepSeek on long answers","DeepSeek на длинных ответах");
    s<<"<svg xmlns=\"http://www.w3.org/2000/svg\" role=\"img\" width=\"720\" height=\"440\" viewBox=\"0 0 720 440\">"
     <<"<title>"<<title<<"</title><rect width=\"720\" height=\"440\" rx=\"18\" fill=\"#111523\"/>"
     <<"<g font-family=\"Arial, sans-serif\">";
    auto txt=[&](int x,int y,int size,View body,View colour="#f4f7ff",bool right=false,int weight=500) {
        s<<"<text x=\""<<x<<"\" y=\""<<y<<"\" font-size=\""<<size<<"\" font-weight=\""<<weight
         <<"\" text-anchor=\""<<(right?"end":"start")<<"\" fill=\""<<colour<<"\">"<<body<<"</text>";
    };
    auto rect=[&](int x,int y,double w,int h,View colour) {
        s<<"<rect x=\""<<x<<"\" y=\""<<y<<"\" width=\""<<fixed(w,2)<<"\" height=\""<<h
         <<"\" rx=\"4\" fill=\""<<colour<<"\"/>";
    };
    constexpr View mint="#54e2cf",steel="#8594bb",muted="#b9c3dd",amber="#ffb365";
    txt(24,41,26,title,"#f4f7ff",false,700);
    txt(24,73,16,tr(ru,"12 prompts in both orders · 1,024 tokens each","12 заданий в двух порядках · по 1 024 токена"),muted);
    rect(24,99,19,12,steel);
    txt(52,111,16,tr(ru,"Default","Штатный режим"),muted);
    rect(225,99,19,12,mint);
    txt(253,111,16,tr(ru,"Adaptive width","Подбор длины черновика"),mint);
    txt(692,111,16,tr(ru,"Pooled tok/s","Общие ток/с"),muted,true);
    constexpr int start=164,scale=7;
    for(int tick:{0,10,20,30,40,50,60}) {
        int x=start+tick*scale;
        View color=tick==50?amber:muted;
        txt(x+6,150,15,std::to_string(tick),color,true);
        s<<"<path d=\"M"<<x<<" 161 V382\" fill=\"none\" stroke=\""
         <<(tick==50?amber:"#30384f")<<"\" stroke-dasharray=\"4 4\"/>";
    }
    for(size_t row=0;row<groups.size();++row) {
        const auto& g=groups[row];
        const int y=173+int(row)*80;
        txt(24,y+17,18,label(row,ru),"#f4f7ff",false,700);
        const double change=g.change();
        txt(24,y+41,16,(change>0?"+":Text())+fmt(change,ru)+"%",mint);
        rect(start,y,g.stock.pooled()*scale,14,steel);
        rect(start,y+24,g.tuned.pooled()*scale,18,mint);
        txt(692,y+13,17,fmt(g.stock.pooled(),ru),muted,true);
        txt(692,y+40,21,fmt(g.tuned.pooled(),ru),"#f4f7ff",true,700);
    }
    txt(24,416,16,tr(ru,"24 pairs · identical output in every pair · one request at a time",
                        "24 пары · все ответы совпали · по одному запросу за раз"),muted);
    s<<"</g></svg>\n";
    return s.str();
}
struct Run {
    char id;
    u64 width,dense,experts;
    View en,ru;
};
constexpr Run modes[]{
    {'a',0,0,0,"Default","Обычно"},
    {'b',0,1,0,"Q8 in place","Q8 без копии"},
    {'c',0,2,0,"Q8 repacked","Q8 с копией"},
    {'i',0,0,1,"Experts 1","Эксперты 1"},
    {'q',0,0,2,"Experts 2","Эксперты 2"},
    {'d',2,0,0,"Default","Обычно"},
    {'e',2,1,0,"Q8 in place","Q8 без копии"},
    {'f',2,2,0,"Q8 repacked","Q8 с копией"},
    {'l',2,0,1,"Experts 1","Эксперты 1"},
    {'t',2,0,2,"Experts 2","Эксперты 2"}
};
using Samples=std::map<char,std::array<double,10>>;
using Totals=std::map<char,Groups>;
void combine(Totals& totals,const Samples& samples) {
    for(const auto& mode:modes) {
        if(!samples.contains(mode.id)) continue;
        const auto& obs=samples.at(mode.id);
        const auto& ref=samples.at(mode.width==0?'a':'d');
        for(size_t i=0;i<obs.size();++i) {
            const bool code=i==0||i==2||i==5||i==7;
            auto& g=totals[mode.id];
            g[0].add(ref[i],obs[i],319);
            g[code?1:2].add(ref[i],obs[i],319);
        }
    }
}
Text short_table(const Totals& totals,bool ru) {
    std::ostringstream s;
    s<<tr(ru,"| Width policy | Kernel | All | Code | Prose | Change¹ | Faster |",
              "| Черновик | Ядро | Все | Код | Текст | Прирост¹ | Быстрее |")
     <<"\n|:--|:--|--:|--:|--:|--:|--:|\n";
    for(const auto& m:modes) {
        if(!totals.contains(m.id))continue;
        const auto& g=totals.at(m.id);
        const auto& all=g[0];
        s<<"| "<<(m.width?tr(ru,"Adaptive","Адаптивный"):tr(ru,"Stock","Штатный"))
         <<" | "<<tr(ru,m.en,m.ru)<<" | **"<<fmt(all.tuned.pooled(),ru)<<"** | "
         <<fmt(g[1].tuned.pooled(),ru)<<" | "<<fmt(g[2].tuned.pooled(),ru)<<" | ";
        if(m.dense||m.experts) {
            s<<(all.change()>0?"+":"")<<fmt(all.change(),ru)<<"% | "<<all.wins<<"/"<<all.tuned.streams.size();
        } else s<<"— | —";
        s<<" |\n";
    }
    return s.str();
}
MatrixReport validate_streams(const Json& data,bool ru) {
    const Words names{"py_cache","en_sky","ts_queue","en_shop","ru_rail","go_pool","en_city","rust_csv","en_clock","ru_weather"};
    const Words order{"cadfeb","etbilqad","daqlibte"};
    const auto& batches=data.at("batches");
    require(data.size()==6 && count(data.at("context"))==1048576 && count(data.at("tokens"))==320 &&
            data.at("thinking")==false && data.at("temperature")==0 && batches.is_array() && batches.size()==3 &&
            data.at("columns")==Words{"task","input_tokens","output_tokens","first_s","last_s","digest"},
            "unexpected projection test settings");
    std::array<Text,10> hashes{};
    std::array<u64,10> inputs{};
    std::set<Text> seen;
    Totals sweep,repeat;
    size_t answers=0;
    for(size_t j=0;j<batches.size();++j) {
        const auto& batch=batches[j];
        const auto& runs=batch.at("runs");
        const bool reverse=j==1;
        require(batch.size()==2 && batch.at("reverse")==reverse && runs.is_array() &&
                runs.size()==order[j].size(),"incomplete projection test");
        Samples samples;
        for(size_t k=0;k<runs.size();++k) {
            const auto& run=runs[k];
            const auto& rows=run.at("rows");
            const auto id=order[j][k];
            const auto mode=std::find_if(std::begin(modes),std::end(modes),[id](auto m){return m.id==id;});
            require(mode!=std::end(modes) && !samples.contains(id) && run.size()==4 &&
                    count(run.at("width"))==mode->width && count(run.at("dense"))==mode->dense &&
                    count(run.at("experts"))==mode->experts && rows.is_array() && rows.size()==10,
                    "invalid profile or order");
            for(size_t i=0;i<10;++i) {
                const auto& r=rows[reverse?9-i:i];
                require(r.is_array() && r.size()==6 && str(r[0])==names[i] && count(r[2])==320,
                        "unexpected projection request");
                const auto input=count(r[1]);
                const auto digest=str(r[5]);
                const double a=real(r[3]),b=real(r[4]);
                if(!j&&!k) {
                    require(seen.insert(digest).second,"duplicate stream for distinct tasks");
                    inputs[i]=input;
                    hashes[i]=digest;
                }
                require(input>0 && input==inputs[i] && a>0 && b>a && b<600 && is_hash(digest,64) &&
                        digest==hashes[i],"inconsistent projection stream");
                samples[id][i]=b-a;
                ++answers;
            }
        }
        combine(j==0?sweep:repeat,samples);
    }
    return {short_table(sweep,ru),short_table(repeat,ru),answers};
}
} // namespace
static Text ahead_chart(const Totals& trials,bool ru) {
    std::ostringstream s;
    auto title=tr(ru,"DeepSeek · reading weights during transfers","DeepSeek · чтение весов во время обмена");
    s<<"<svg xmlns=\"http://www.w3.org/2000/svg\" role=\"img\" width=\"720\" height=\"448\" viewBox=\"0 0 720 448\">"
     <<"<title>"<<title<<"</title><rect width=\"720\" height=\"448\" rx=\"18\" fill=\"#111523\"/>"
     <<"<g font-family=\"Arial, sans-serif\">";
    auto txt=[&](int x,int y,int size,View body,View colour="#f4f7ff",bool right=false,int weight=500) {
        s<<"<text x=\""<<x<<"\" y=\""<<y<<"\" font-size=\""<<size<<"\" font-weight=\""<<weight
         <<"\" text-anchor=\""<<(right?"end":"start")<<"\" fill=\""<<colour<<"\">"<<body<<"</text>";
    };
    auto rect=[&](int x,int y,double w,int h,View colour) {
        s<<"<rect x=\""<<x<<"\" y=\""<<y<<"\" width=\""<<fixed(w,2)<<"\" height=\""<<h
         <<"\" rx=\"4\" fill=\""<<colour<<"\"/>";
    };
    constexpr View mint="#54e2cf",steel="#8594bb",muted="#b9c3dd",amber="#ffb365";
    txt(24,41,25,title,"#f4f7ff",false,700);
    txt(24,72,16,tr(ru,"Pooled tok/s · 20 responses per setting · 320 tokens per response",
                       "Общая скорость в ток/с · 20 ответов на режим · по 320 токенов"),muted);
    txt(24,113,16,tr(ru,"Limit","Лимит"),muted);
    txt(118,113,16,tr(ru,"Code","Код"),mint);
    txt(321,113,16,tr(ru,"Prose","Текст"),steel);
    txt(582,113,16,tr(ru,"Pooled","Все"),muted,true);
    txt(694,113,16,tr(ru,"Change","Прирост"),muted,true);
    constexpr double scale=2.0;
    for(int i=0;i<5;++i){
        const auto& g=trials.at(char('0'+i));
        const int y=151+i*51;
        const double change=g[0].change();
        require(g[0].tuned.streams.size()==20 && g[1].tuned.streams.size()==8 &&
                g[2].tuned.streams.size()==12,"unexpected read-ahead samples");
        if(i==0)rect(12,y-24,696,39,"#1b243b");
        txt(24,y,17,i?std::to_string(2*i)+Text(tr(ru," MiB"," МиБ")):Text(tr(ru,"Off","Выкл.")),"#f4f7ff",false,700);
        for(int j:{1,2}){
            const int start=j==1?118:321;
            const double rate=g[j].tuned.pooled();
            require(rate>0 && rate<=65,"invalid chart scale");
            rect(start,y-12,130,13,"#30384f");
            rect(start,y-12,scale*rate,13,j==1?mint:steel);
            rect(start+99,y-15,2,19,amber);
            txt(start+188,y,16,fmt(rate,ru),"#f4f7ff",true,600);
        }
        txt(582,y,18,fmt(g[0].tuned.pooled(),ru),"#f4f7ff",true,700);
        txt(694,y,18,i?(change>0?"+":Text())+fmt(change,ru)+"%":"—",
            i?(change>=0?mint:amber):muted,true,700);
    }
    rect(24,389,3,18,amber);
    txt(37,404,15,tr(ru,"50 tok/s","50 ток/с"),amber);
    txt(694,404,15,tr(ru,"Same draft policy · temperature 0 · 10 prompts in both orders",
                       "Один режим черновика · температура 0 · 10 заданий в двух порядках"),muted,true);
    s<<"</g></svg>\n";
    return s.str();
}

namespace {
using Orders=std::array<paired_times::Clusters<10>,2>;
using Extensions=std::map<Text,std::map<char,Orders>>;
struct RepeatCheck {
    size_t both{};
    paired_times::Estimate estimate;
    explicit RepeatCheck(const Orders& orders) {
        paired_times::Clusters<10> clustered{};
        for(size_t i=0;i<clustered.size();++i) {
            const auto& a=orders[0][i];
            const auto& b=orders[1][i];
            for(double t:{a[0],a[1],b[0],b[1]})require(t>0,"missing order");
            clustered[i]={a[0]+b[0],a[1]+b[1]};
            both+=a[1]<a[0]&&b[1]<b[0];
        }
        estimate=paired_times::analyze(clustered);
    }
};
Text probability(double x,bool ru) {
    auto t=fixed(x,4);
    if(ru)std::replace(t.begin(),t.end(),'.',',');
    return t;
}
std::map<Text,Text> repeat_checks(const Extensions& trials,bool ru) {
    // All five mid-transfer choices and all four split schedules compete
    // for the same follow-up. Compare each with its own local control.
    require(trials.size()==2&&trials.at("mid").size()==5&&trials.at("combined").size()==4,
            "incomplete extension sweep");
    std::map<Text,std::map<char,RepeatCheck>> checks;
    std::vector<double> raw;
    for(const auto& [label,runs]:trials) {
        for(const auto& [id,orders]:runs) {
            auto pos=checks[label].try_emplace(id,orders).first;
            raw.push_back(pos->second.estimate.p);
        }
    }
    const auto adjusted=paired_times::holm(raw);
    size_t i=0;
    std::map<Text,Text> result;
    for(const auto& [label,runs]:checks) {
        std::ostringstream s;
        s<<"\n<details>\n<summary>"
         <<tr(ru,"How often did the gain survive reversing the order?",
                  "Как часто выигрыш сохранялся при смене порядка?")
         <<"</summary>\n\n"
         <<tr(ru,"| Mode | Won both passes | 95% interval | p | Holm p |",
                  "| Режим | Победа в обоих проходах | Интервал 95% | p | p по Холму |")
         <<"\n|:--|--:|--:|--:|--:|\n";
        for(const auto& [id,r]:runs) {
            const auto& e=r.estimate;
            s<<"| "<<id<<" | "<<r.both<<"/10 | "<<fmt(e.lower,ru)<<"% … "<<fmt(e.upper,ru)
             <<"% | "<<probability(e.p,ru)<<" | "<<probability(adjusted.at(i++),ru)<<" |\n";
        }
        s<<"\n"<<tr(ru,
            "Each of ten prompts contributes both runs. The interval describes variation across prompts in the pooled rate change (50,000 bootstrap samples per mode). The two-sided sign-flip test flips the paired time differences in all 1,024 ways. Holm adjustment covers all nine modes tested on top of 8 MiB across both experiments. These checks assume exchangeable timing differences under the null. Shared startup and thermal drift can affect a whole run.",
            "Для каждого из десяти заданий оба прохода учитываются вместе. Интервал показывает разброс изменения общей скорости при 50 000 повторных выборках заданий для каждого режима. Для двусторонней проверки перебрали 1 024 комбинации знаков парных разностей времени. Поправка Холма охватывает все девять режимов двух опытов с базовым чтением 8 МиБ. Проверка предполагает равновероятные знаки разностей при отсутствии эффекта. Условия запуска и нагрев могут влиять на весь проход.")
         <<"\n\n</details>\n";
        result.emplace(label,s.str());
    }
    return result;
}
} // namespace

ExchangeReport exchange_trials(const Json& data,bool ru) {
    // Each run in a trial shares a binary, prompt sequence and local control.
    // Time only the 319 inter-token gaps. The first token has its own cost.
    struct Expected { View section,order,modes; };
    static constexpr Expected expected[]{
        {"adaptive","roundtrip","20"},
        {"adaptive","roundtrip","02"},
        {"ahead","forward","42013657"},
        {"ahead","reverse","75631024"},
        {"overlap","forward","0518932467"},
        {"split","forward","10324"},
        {"large","forward","2156079834"},
        {"books","forward","1032"},
        {"books","reverse","2301"},
        {"vocab","forward","13024"},
        {"vocab","reverse","42031"},
        {"mid","forward","250431"},
        {"mid","reverse","134052"},
        {"combined","forward","13024"},
        {"combined","reverse","42031"},
    };
    const Words names{"py_cache","en_sky","ts_queue","en_shop","ru_rail","go_pool","en_city","rust_csv","en_clock","ru_weather"};
    const Words columns{"task","input_tokens","output_tokens","first_s","last_s","digest"};
    const auto& trials=data.at("trials");
    require(data.size()==6 && count(data.at("context"))==1048576 && count(data.at("tokens"))==320 &&
            data.at("thinking").is_boolean() && !data.at("thinking").get<bool>() &&
            real(data.at("temperature"))==0 && trials.is_array() && trials.size()==std::size(expected) &&
            data.at("columns").is_array() && data.at("columns").get<Words>()==columns,
            "unexpected exchange settings");
    std::array<Text,10> hashes{};
    std::array<u64,10> inputs{};
    std::set<Text> seen;
    std::map<Text,Totals> series;
    ExchangeReport report;
    Extensions extensions;
    for(size_t j=0;j<trials.size();++j) {
        const auto& batch=trials[j];
        const auto& runs=batch.at("runs");
        const auto spec=expected[j];
        require(batch.size()==3 && str(batch.at("section"))==spec.section &&
                str(batch.at("order"))==spec.order && runs.is_array() &&
                runs.size()==spec.modes.size(),"unexpected exchange trial");
        const size_t n=spec.order=="roundtrip"?20:10;
        std::map<char,std::vector<double>> elapsed;
        for(size_t k=0;k<runs.size();++k) {
            const auto& control=runs[k];
            const auto& rows=control.at("rows");
            const auto id=spec.modes[k];
            require(control.size()==2 && count(control.at("mode"))==static_cast<u64>(id-'0') &&
                    !elapsed.contains(id) && rows.is_array() && rows.size()==n,"unexpected exchange profile");
            auto& stream=elapsed[id];
            for(size_t r=0;r<n;++r) {
                const size_t i=spec.order=="reverse"?9-r:r<10?r:19-r;
                const auto& row=rows[r];
                require(row.is_array() && row.size()==6 && str(row[0])==names[i] && count(row[2])==320,
                        "unexpected exchange prompt");
                auto digest=str(row[5]);
                const auto input=count(row[1]);
                const double first=real(row[3]),last=real(row[4]);
                if(!j&&!k&&r<10) {
                    require(seen.insert(digest).second,"same digest for distinct prompts");
                    hashes[i]=digest;
                    inputs[i]=input;
                }
                require(input>0 && input<100 && input==inputs[i] && digest==hashes[i] &&
                        is_hash(digest,64) && first>0 && last>first && last<600,
                        "inconsistent exchange stream");
                stream.push_back(last-first);
                ++report.answers;
            }
        }
        auto& totals=series[Text(spec.section)];
        const auto& base=elapsed.at('0');
        for(const auto& [id,output]:elapsed) {
            auto& groups=totals[id];
            for(size_t r=0;r<n;++r) {
                const size_t i=spec.order=="reverse"?9-r:r<10?r:19-r;
                const bool code=i==0||i==2||i==5||i==7;
                if(id!='0'&&(spec.section=="mid"||spec.section=="combined")) {
                    require(n==10,"invalid paired schedule");
                    auto& row=extensions[Text(spec.section)][id][spec.order=="reverse"][i];
                    require(row[0]==0&&row[1]==0,"duplicate paired task");
                    row={base[r],output[r]};
                }
                groups[0].add(base[r],output[r],319.);
                groups[code?1:2].add(base[r],output[r],319.);
            }
        }
    }
    const auto checks=repeat_checks(extensions,ru);
    report.chart=ahead_chart(series.at("ahead"),ru);
    for(const auto& [label,runs]:series) {
        std::ostringstream s;
        s<<tr(ru,"| Mode | n | Median | Pooled | Code | Prose | Change | Wins |",
                 "| Режим | n | Медиана | Все | Код | Текст | Прирост | Победы |")
         <<"\n|:--|--:|--:|--:|--:|--:|--:|--:|\n";
        for(const auto& [id,g]:runs) {
            const auto& all=g[0];
            const auto n=all.tuned.streams.size();
            require(all.stock.streams==runs.at('0')[0].tuned.streams,"unmatched controls");
            s<<"| "<<id<<" | "<<n<<" | "<<fmt(median(all.tuned.streams),ru)
             <<" | **"<<fmt(all.tuned.pooled(),ru)<<"** | "<<fmt(g[1].tuned.pooled(),ru)
             <<" | "<<fmt(g[2].tuned.pooled(),ru)<<" | ";
            if(id=='0')s<<"— | —";
            else s<<(all.change()>0?"+":"")<<fmt(all.change(),ru)<<"% | "<<all.wins<<"/"<<n;
            s<<" |\n";
        }
        if(checks.contains(label))s<<checks.at(label);
        report.tables.emplace(label,s.str());
    }
    return report;
}
LongTables long_exchanges(const Json& data,bool ru) {
    const auto reference=json(root()/"experiments/deepseek-projections/holdout.json");
    parse_holdout(reference);
    require(data.size()==5 && count(data.at("context"))==1048576 && count(data.at("temperature"))==0 &&
            count(data.at("output_limit"))==1024 && data.at("thinking").is_boolean() &&
            !data.at("thinking").get<bool>(),"unexpected long run settings");
    const auto& trials=data.at("trials");
    require(trials.is_array() && trials.size()==3,"long trials missing");
    auto table=[&](size_t k,View name,View control,View tuned) {
        const auto& test=trials[k];
        const auto& runs=test.at("runs");
        require(test.size()==2 && str(test.at("trial"))==name && runs.is_array() && runs.size()==4,
                "unexpected long trial");
        const auto& first=runs[0].at("rows");
        require(first.is_array() && first.size()==12,"missing long answers");
        for(size_t i=0;i<first.size();++i) {
            const auto& expected=reference.at("runs")[0].at("rows")[i];
            require(str(first[i].at("digest"))==str(expected.at("digest")) &&
                    count(first[i].at("input_tokens"))==count(expected.at("input_tokens")),"holdout mismatch");
        }
        auto config=reference;
        config["runs"]=runs;
        Text note;
        const auto values=parse_holdout(config,control,tuned,&note,ru);
        return holdout_table(values,ru,true)+note;
    };
    return {table(0,"prefetch","default","width-2-ahead-4"),
            table(1,"experts","width-2","width-2-experts-1"),
            table(2,"extension","width-2-ahead-4","split-ahead-2")};
}

MatrixReport projection_trials(const Json& data,bool ru) {
    return validate_streams(data,ru);
}
ProjectionReport projections(const Json& trials,bool ru) {
    const auto parsed=parse_holdout(trials);
    return {holdout_table(parsed,ru),holdout_chart(parsed,ru),2*parsed[0].stock.streams.size()};
}
} // namespace st::pages
