// SPDX-License-Identifier: MIT
#pragma once
#include "schedule.hpp"

// One direct comparison per model. Never chain ratios from different sessions.
namespace st::engine_pairs {
inline constexpr u64 forward=10279,reverse=63181;
// Pair by task across launches. A/B always receive identical inputs inside
// each pair. A task may have a second, seed-dependent input in the BA run.
inline void input_groups(drafts::Study& s,const Json& data){
    require(!s.parts.contains("fixed-input") && !s.parts.contains("changed-input") &&
            !s.parts.contains("stable-output"),"duplicate input groups");
    const auto& runs=data.at("runs");
    const auto& a=runs.at(0).at("samples");
    const auto& b=runs.at(1).at("samples");
    require(a.size()==28 && b.size()==28,"incomplete input groups");
    std::set<Text> tasks,requests;
    drafts::Pair fixed,changed,stable;
    for(size_t i=0;i<a.size();++i){
        const auto& left=a.at(i);
        const auto& right=b.at(b.size()-i-1);
        require(left.at("task")==right.at("task") && tasks.insert(str(left.at("task"))).second,
                "unexpected reverse task order");
        const auto first=str(left.at("request")),second=str(right.at("request"));
        const bool repeat=first==second;
        require(requests.insert(first).second && (repeat || requests.insert(second).second),
                "different tasks have the same request");
        auto& dst=repeat?fixed:changed;
        for(const auto* row:{&left,&right})dst.append(row->at("base"),row->at("patch"));
        if(!repeat)continue;
        require(left.at("prompt")==right.at("prompt"),"token count changed for repeated input");
        const auto& before=left.at("base");
        const auto& after=right.at("base");
        bool equal=true;
        for(const auto field:{"sha256","reason","reason_chars","finish","tokens","calls","ok"})
            equal=equal && before.at(field)==after.at(field);
        // verify() already checked every output against the other build.
        if(equal)stable.append(before,after);
    }
    const auto& all=s.at("all");
    require(fixed.n==28 && changed.n==28 && requests.size()==42 && stable.n<=14 &&
            fixed.ok+changed.ok==all.ok && fixed.wins+changed.wins==all.wins &&
            fixed.base.tokens+changed.base.tokens==all.base.tokens &&
            std::abs(fixed.base.seconds+changed.base.seconds-all.base.seconds)<1.e-8 &&
            std::abs(fixed.patch.seconds+changed.patch.seconds-all.patch.seconds)<1.e-8,
            "input groups do not match engine totals");
    s.parts.emplace("fixed-input",std::move(fixed));
    s.parts.emplace("changed-input",std::move(changed));
    s.parts.emplace("stable-output",std::move(stable));
}
inline drafts::Study read(const Json& data,View id){
    auto s=drafts::verify(data);
    const auto& runs=data.at("runs");
    require(id==s.id && count(runs[0].at("seed"))==forward &&
            count(runs[1].at("seed"))==reverse,"unexpected inputs for engine comparison");
    const auto& p=s.at("all");
    require(p.n==56 && s.at("AB").n==28 && s.at("BA").n==28 &&
            p.base.tokens==p.patch.tokens && p.ok==s.at("passed").n,
            "incomplete engine comparison");
    input_groups(s,data);
    return s;
}
inline drafts::List direct(const drafts::List& prior){
    const auto dir=root()/"experiments/engine-pairs/results";
    drafts::List records;
    std::set<Text> ids;
    for(const auto& item:prior){
        require(ids.insert(item.id).second,"duplicate engine profile");
        auto data=json(dir/(item.id+".json"));
        auto s=read(data,item.id);
        require(s.model==item.model,"model identity changed");
        records.push_back(std::move(s));
    }
    require(records.size()==8 && records.front().id=="muse","unexpected engine comparison roster");
    for(const auto& entry:fs::directory_iterator(dir)){
        require(entry.is_regular_file() && entry.path().extension()==".json" &&
                ids.contains(entry.path().stem().string()),"unlisted engine comparison");
    }
    return records;
}
inline Text num(double v,bool ru,int digits=2){
    auto s=fixed(v,digits);
    if(ru)std::replace(s.begin(),s.end(),'.',',');
    return s;
}
inline Text pct(double v,bool ru,int digits=2){
    if(std::abs(v)<0.5*std::pow(10.,-digits))v=0;
    return (v<0?Text("−"):v>0?Text("+"):Text())+num(std::abs(v),ru,digits)+"%";
}
inline Text range(schedule::Bounds b,bool ru){
    return pct(b.low,ru)+" … "+pct(b.high,ru);
}
inline const Words kinds{"open","tools","data","long","checks"};
struct Sensitivity {
    double low=0, high=0;
};
inline Sensitivity excluding_one(const drafts::Study& r){
    const auto& all=r.at("all");
    size_t pairs=0, correct=0, wins=0;
    u64 tokens=0;
    double a=0, b=0;
    Sensitivity range{};
    for(const auto& key:kinds){
        const auto& g=r.at(key);
        require(g.n>0 && g.n<all.n && g.n%2==0 && g.n>=g.ok && g.n>=g.wins &&
                g.base.seconds>0 && g.base.seconds<all.base.seconds &&
                g.patch.seconds>0 && g.patch.seconds<all.patch.seconds &&
                g.base.tokens && g.base.tokens==g.patch.tokens,"missing task family");
        // Pool wall times again, never subtract one percentage from another.
        const auto saved=100*(1-(all.patch.seconds-g.patch.seconds)/(all.base.seconds-g.base.seconds));
        if(!pairs)range={saved,saved};
        range.low=std::min(range.low,saved);
        range.high=std::max(range.high,saved);
        pairs+=g.n;
        tokens+=g.base.tokens;
        correct+=g.ok;
        wins+=g.wins;
        a+=g.base.seconds;
        b+=g.patch.seconds;
    }
    require(pairs==56 && pairs==all.n && correct==all.ok && wins==all.wins &&
            tokens==all.base.tokens && tokens==all.patch.tokens &&
            std::abs(a-all.base.seconds)<1e-8 && std::abs(b-all.patch.seconds)<1e-8,
            "task families do not reproduce the total");
    return range;
}
inline Text by_family(const drafts::List& rows,bool ru){
    require(rows.size()==8,"expected eight engine profiles");
    const auto& first=rows.front();
    const Words titles=ru?Words{"Текст и код","Инструменты","Данные и правки","Длинный вход","Короткие проверки"}:
                            Words{"Prose and code","Tool calls","Data and edits","Long inputs","Short checks"};
    std::ostringstream t;
    t<<(ru?"\n### На каких запросах сэкономили время\n\n":"\n### Which requests saved time?\n\n")
     <<(ru?"Указана экономия полного времени ответа. Минус означает замедление. В скобках указано число пар запросов на модель. В последнем столбце показан разброс общей экономии, если по очереди убрать из расчёта каждый из пяти типов запросов.":
            "Each column shows wall time saved. Negative values mean slower responses. Counts in parentheses are pairs per model. The last column gives the range of overall savings when leaving out one of the five groups at a time.")
     <<"\n\n| "<<(ru?"Модель":"Model")<<" |";
    for(size_t j=0;j<kinds.size();++j)t<<" "<<titles.at(j)<<" ("<<first.at(kinds[j]).n<<") |";
    t<<(ru?" Без одной группы |":" Excluding one group |")<<"\n|:--|--:|--:|--:|--:|--:|--:|\n";
    for(const auto& r:rows){
        const auto s=excluding_one(r);
        t<<"| "<<r.model<<" |";
        for(const auto& key:kinds){
            const auto& g=r.at(key);
            require(g.n==first.at(key).n,"task counts differ by model");
            t<<" "<<pct(g.saved(),ru)<<" |";
        }
        t<<" "<<pct(s.low,ru)<<" … "<<pct(s.high,ru)<<" |\n";
    }
    return t.str();
}
inline Text table(const drafts::List& rows,bool ru){
    std::ostringstream t;
    t<<(ru?"| Модель | Ток/с | Прирост | Интервал 95% | За 56 ответов, с | Экономия | Верно |":
           "| Model | tok/s | Rate change | 95% interval | Total for 56 answers, s | Time saved | Passed |")
     <<"\n|:--|--:|--:|--:|--:|--:|--:|\n";
    auto pair=[&](double a,double b){return num(a,ru)+" → "+num(b,ru);};
    for(const auto& r:rows){
        const auto& p=r.at("all");
        const auto q=schedule::paired(r);
        t<<"| ["<<r.model<<"](results/"<<r.id<<".json) | "<<pair(p.base.rate(),p.patch.rate())
         <<" | "<<pct(q.decode,ru)<<" | "<<range(q.rate,ru)<<" | "<<pair(p.base.seconds,p.patch.seconds)
         <<" | "<<pct(p.saved(),ru)<<" | "<<p.ok<<"/"<<p.n<<" |\n";
    }
    t<<(ru?"\n### Влияние порядка запуска\n\n":"\n### Launch order\n\n")
     <<(ru?"| Модель | Экономия AB | Экономия BA | Интервал 95% | Быстрее | Первый токен, мс |":
           "| Model | Time saved AB | Time saved BA | 95% interval | Faster | First token, ms |")
     <<"\n|:--|--:|--:|--:|--:|--:|\n";
    for(const auto& r:rows){
        const auto& p=r.at("all");
        t<<"| "<<r.model<<" | "<<pct(r.at("AB").saved(),ru)<<" | "<<pct(r.at("BA").saved(),ru)
         <<" | "<<range(schedule::paired(r).saved,ru)<<" | "<<p.wins<<"/"<<p.n<<" | "
         <<pair(p.base.median_first()*1000,p.patch.median_first()*1000)<<" |\n";
    }
    t<<by_family(rows,ru);
    t<<(ru?"\n### Повторяемость и новые входные данные\n\n":"\n### Repeatability and changed inputs\n\n")
     <<(ru?"У каждой модели 42 разных входа. У 14 заданий мы повторили запрос без изменений, у 14 других сгенерировали новые данные во втором проходе. В каждой группе по 28 пар A/B. Последняя колонка сравнивает ответы на один и тот же запрос между проходами после перезапуска. Внутри пары A/B ответы совпали во всех случаях. В группах разные виды заданий, поэтому по ним нельзя измерить влияние повторения самого по себе.":
            "Each model saw 42 distinct inputs. We repeated 14 requests exactly and generated new data on the second pass for 14 other tasks. Each group has 28 A/B pairs. The last column compares outputs on identical requests across restarts. Every A/B pair matched within a pass. The groups cover different tasks, so this comparison cannot isolate the effect of repetition.")
     <<(ru?"\n\n| Модель | Экономия, повтор | Верно | Экономия, два входа | Верно | Совпало между проходами |":
            "\n\n| Model | Time saved, repeated | Passed | Time saved, two inputs | Passed | Matched across restarts |")
     <<"\n|:--|--:|--:|--:|--:|--:|\n";
    for(const auto& r:rows){
        t<<"| "<<r.model<<" |";
        for(const auto k:{"fixed-input","changed-input"}){
            const auto& g=r.at(k);
            t<<" "<<pct(g.saved(),ru)<<" | "<<g.ok<<"/"<<g.n<<" |";
        }
        t<<" "<<r.at("stable-output").n<<"/14 |\n";
    }
    return t.str();
}
inline Text chart(const drafts::List& input,bool ru,bool phone){
    auto tr=[&](View a,View b){return Text(ru?b:a);};
    struct Point { Text name; double before,after,value; schedule::Bounds band; };
    std::vector<Point> data;
    double lo=0.,hi=0.;
    for(const auto& r:input){
        const auto& p=r.at("all");
        const auto q=schedule::paired(r);
        data.push_back({r.model,p.base.seconds,p.patch.seconds,p.saved(),q.saved});
        lo=std::min({lo,q.saved.low,p.saved()});hi=std::max({hi,q.saved.high,p.saved()});
    }
    require(data.size()==8,"expected eight engine profiles");
    std::stable_sort(data.begin(),data.end(),[](const auto& a,const auto& b){return a.value>b.value;});
    lo=5*std::floor((lo-1)/5);hi=5*std::ceil((hi+1)/5);
    const int w=phone?536:1120,pad=phone?23:39;
    const int left=phone?pad+14:385,right=phone?w-pad-16:w-195;
    const int header=phone?156:158,row=phone?142:90;
    const int end=header+row*int(data.size()),h=end+(phone?109:88);
    auto at=[&](double z){return left+int(std::lround((z-lo)/(hi-lo)*(right-left)));};
    std::ostringstream s;
    constexpr View mint="#54e3cf",white="#f5f7ff",sky="#bac8df",violet="#beb2ff",orange="#ffb996";
    auto label=[&](int x,int y,int px,int wt,View color,View t,View anchor="start"){
        s<<"<text x=\""<<x<<"\" y=\""<<y<<"\" font-size=\""<<px<<"\" font-weight=\""<<wt
         <<"\" text-anchor=\""<<anchor<<"\" fill=\""<<color<<"\">"<<escape_xml(t)<<"</text>\n";
    };
    auto segment=[&](int x0,int y0,int x1,int y1,int size,View color){
        s<<"<line x1=\""<<x0<<"\" y1=\""<<y0<<"\" x2=\""<<x1<<"\" y2=\""<<y1
         <<"\" stroke=\""<<color<<"\" stroke-linecap=\"round\" stroke-width=\""<<size<<"\"/>\n";
    };
    auto title=tr("Time saved on 56 requests","Экономия времени на 56 запросах");
    s<<"<svg xmlns=\"http://www.w3.org/2000/svg\" role=\"img\" width=\""<<w<<"\" height=\""<<h
     <<"\" viewBox=\"0 0 "<<w<<" "<<h<<"\" aria-labelledby=\"head desc\" font-family=\"Arial,Helvetica,sans-serif\">"
     <<"<title id=\"head\">"<<title<<"</title><desc id=\"desc\">"
     <<tr("Same requests and matching outputs. Dots show time saved. Lines show 95% paired bootstrap intervals.",
           "Одинаковые запросы и ответы. Точки показывают экономию времени, линии показывают 95% интервалы парной повторной выборки.")
     <<"</desc>\n<rect width=\"100%\" height=\"100%\" rx=\"24\" fill=\"#111528\"/>\n";
    label(pad,49,phone?27:36,700,white,title);
    label(pad,86,phone?21:23,500,sky,tr("Initial → deployed build  ·  Two GPUs","Первая → текущая сборка  ·  Два GPU"));
    if(!phone){
        label(pad,135,19,600,sky,tr("Total time in seconds","Общее время в секундах"));
        label(w-pad,135,19,600,sky,tr("Time saved","Экономия"),"end");
    }
    auto ticks=[&](int y){
        const int stride=hi-lo>60?20:10;
        label(at(0),y,18,700,white,"0%","middle");
        for(int tick=stride;tick<=int(hi);tick+=stride)
            label(at(tick),y,18,500,sky,num(tick,ru,0)+"%","middle");
        for(int tick=-stride;tick>=int(lo);tick-=stride)
            label(at(tick),y,18,500,sky,pct(tick,ru,0),"middle");
    };
    ticks(135);
    int y=header;
    for(const auto& p:data){
        const int mid=y+(phone?98:44);
        const View shade=p.band.low>0?mint:p.band.high<0?orange:violet;
        segment(pad,y,w-pad,y,1,"#303750");
        label(pad,y+34,phone?23:22,700,white,p.name);
        label(pad,y+66,20,500,sky,num(p.before,ru)+" → "+num(p.after,ru)+tr(" s"," с"));
        label(w-pad,y+(phone?34:52),phone?24:25,700,shade,pct(p.value,ru),"end");
        segment(left,mid,right,mid,4,"#28334c");
        segment(at(0),mid-16,at(0),mid+16,2,"#ced8ed");
        segment(at(p.band.low),mid,at(p.band.high),mid,8,shade);
        s<<"<circle cx=\""<<at(p.value)<<"\" cy=\""<<mid<<"\" r=\"9\" fill=\""<<shade
         <<"\" stroke=\"#111528\" stroke-width=\"3\"/>\n";
        y+=row;
    }
    segment(pad,end,w-pad,end,1,"#303750");
    label(pad,end+34,phone?20:21,500,sky,tr("Line = 95% interval across tasks","Линия — интервал 95% по задачам"));
    const auto crossed=std::any_of(data.begin(),data.end(),[](const auto& p){return p.band.low<=0 && p.band.high>=0;});
    label(pad,end+65,phone?18:19,500,crossed?violet:sky,
          crossed?tr("Purple marks an interval that includes zero","Фиолетовый — интервал включает ноль"):
                  tr("Right of zero means less time","Правее нуля — меньше времени"));
    s<<"</svg>\n";
    return s.str();
}
} // namespace st::engine_pairs
