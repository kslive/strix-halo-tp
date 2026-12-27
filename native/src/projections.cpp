// SPDX-License-Identifier: MIT
#include "projections.hpp"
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
Groups parse_holdout(const Json& data) {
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
        require(batch.size()==3 && batch.at("mode")==((j==1||j==2)?"marginal":"default") &&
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
Text holdout_table(const Groups& groups,bool ru) {
    std::ostringstream s;
    s<<tr(ru,"| Tasks | Default | Adaptive | Change | Faster | At least 50¹ |",
              "| Задания | Обычно | С настройкой | Прирост | Быстрее | От 50¹ |")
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
MatrixReport projection_trials(const Json& data,bool ru) {
    return validate_streams(data,ru);
}
ProjectionReport projections(const Json& trials,bool ru) {
    const auto parsed=parse_holdout(trials);
    return {holdout_table(parsed,ru),holdout_chart(parsed,ru),2*parsed[0].stock.streams.size()};
}
} // namespace st::pages
