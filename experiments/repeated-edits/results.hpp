// SPDX-License-Identifier: MIT
#pragma once
#include "measurements.hpp"
#include "../field-transfer/figures.hpp"

namespace st::repeated_edits {
using field_transfer::decimal;
using field_transfer::change;
using field_transfer::interval;
inline Text describe(const Set& run,bool ru){
    const auto g=totals(run);
    check_gate(g);
    auto l=[=](View a,View b){return Text(ru?b:a);};
    return "**"+run.title+"** · "+l("Time for 12 edits ","Время на 12 правок ")+
        "**"+interval(g.edits.all,ru)+l(" s"," с")+"** ("+change(g.edits.all.saving(),ru)+"). "+
        l("Time on 63 mixed prompts changed by ","Время на 63 смешанных запросах изменилось на ")+
        change(g.general.all.saving(),ru)+". "+
        l("All 85 outputs matched. Checks passed on ","Все 85 ответов совпали. Прошли проверку ")+
        std::to_string(g.combined.all.ok)+"/85.";
}
inline Text example(size_t i,bool ru){
    return (ru?Words{"Swift · варианты","Python · вызовы","TS · маршруты","SQL · имена таблиц","Русские ресурсы","Kotlin · метрики"}:
               Words{"Swift · cases","Python · calls","TS · routes","SQL · table names","Russian labels","Kotlin · metrics"}).at(i);
}
inline std::array<Summary,6> formats(const Set& run){
    std::array<Summary,6> groups;
    const auto list=requests(0);
    for(const auto& z:run.samples){
        if(z.group==2||z.control)continue;
        auto at=std::find(list.begin(),list.begin()+6,z.task);
        require(at!=list.begin()+6,"unknown edit type");
        groups.at(size_t(at-list.begin())).append(z);
    }
    for(const auto& f:groups)require(f.n==2,"each edit must appear twice");
    return groups;
}
inline Text sensitivity(const Set& run,bool ru){
    const auto t=totals(run).edits.all;
    auto bins=formats(run);
    std::array<double,6> savings{};
    std::array<std::vector<double>,2> times;
    std::vector<double> changes;
    for(size_t j=0;j<bins.size();++j){
        auto a=t.wall[0]-bins[j].wall[0],b=t.wall[1]-bins[j].wall[1];
        require(a&&b,"missing edit times");
        savings[j]=100.*(1.-double(b)/double(a));
    }
    for(const auto& z:run.samples){
        if(z.group==2||z.control)continue;
        for(size_t i=0;i<2;++i)times[i].push_back(z.replies[i].wall/1.e6);
        changes.push_back(100.*(1.-double(z.replies[1].wall)/double(z.replies[0].wall)));
    }
    const auto med=[](std::vector<double> v){
        require(v.size()==12,"unexpected edits");
        std::sort(v.begin(),v.end());
        return (v[5]+v[6])/2.;
    };
    const auto [low,high]=std::minmax_element(savings.begin(),savings.end());
    auto l=[=](View a,View b){return Text(ru?b:a);};
    return l("Median time per edit ","Медианное время правки ")+decimal(med(times[0]),2,ru)+" → "+
           decimal(med(times[1]),2,ru)+l(" s. The median paired time change was "," с. Медиана изменений времени по парам ")+
           change(med(changes),ru)+l(". Removing one edit type at a time gives total time changes from ",
             ". Если по очереди убрать из расчёта каждый вид правок, суммарное время меняется от ")+
           change(*high,ru)+l(" to "," до ")+change(*low,ru)+
           l(". This range describes sensitivity to task selection.",". Так можно оценить влияние состава выборки.");
}
inline Text details(const Set& run,bool ru){
    auto l=[=](View a,View b){return Text(ru?b:a);};
    const auto g=totals(run);
    const auto types=formats(run);
    std::ostringstream s;
    s<<l("| Group | Passed | Total seconds A → B | Change | AB | BA | Passing only | B faster |\n",
         "| Серия | Прошли | Сумма секунд A → B | Изменение | AB | BA | На верных | B быстрее |\n")
     <<"|---|---:|---:|---:|---:|---:|---:|---:|\n";
    auto row=[&](View name,const Slice& group){
        s<<"| "<<name<<" | "<<group.all.ok<<"/"<<group.all.n<<" | "<<interval(group.all,ru,3)<<" | "
         <<change(group.all.saving(),ru)<<" | "<<change(group.orders[0].saving(),ru)<<" | "
         <<change(group.orders[1].saving(),ru)<<" | "<<change(group.valid.saving(),ru)<<" | "
         <<group.wins<<"/"<<group.all.n<<" |\n";
    };
    row(l("Edits","Правки"),g.edits);
    row(l("Controls","Контроль"),g.controls);
    row(l("Mixed prompts","Смешанные"),g.general);
    row(l("All","Всего"),g.combined);
    s<<l("\n| Edit | Passed | Total seconds A → B | Change |\n",
         "\n| Правка | Прошли | Сумма секунд A → B | Изменение |\n")<<"|---|---:|---:|---:|\n";
    for(size_t i=0;i<types.size();++i){
        const auto& t=types[i];
        s<<"| "<<example(i,ru)<<" | "<<t.ok<<"/2 | "<<interval(t,ru,3)<<" | "<<change(t.saving(),ru)<<" |\n";
    }
    return s.str()+"\n"+sensitivity(run,ru);
}
inline Text chart(const Set& run,bool ru,bool phone){
    auto l=[=](View a,View b){return Text(ru?b:a);};
    auto groups=formats(run);
    const auto g=totals(run);
    constexpr View ink="#F7FAFF",muted="#BACAE4",old="#91A4CB",green="#64ECD2",warn="#FFAC7A";
    const int w=phone?620:1160,p=phone?30:47,step=phone?119:81,head=phone?229:187;
    const int foot=head+step*6,h=foot+(phone?104:82);
    const auto title=l("Repeated edits","Повторяющиеся правки");
    std::ostringstream s;
    s<<"<svg xmlns=\"http://www.w3.org/2000/svg\" width=\""<<w<<"\" height=\""<<h
     <<"\" viewBox=\"0 0 "<<w<<" "<<h<<"\" role=\"img\" font-family=\"Arial, sans-serif\">\n"
     <<"<title>"<<run.title<<" · "<<title<<"</title>\n"
     <<"<defs><linearGradient id=\"shade\" x2=\"0.7\" y2=\"1\"><stop stop-color=\"#101A2D\"/>"
       "<stop offset=\"1\" stop-color=\"#14162B\"/></linearGradient><linearGradient id=\"speed\">"
       "<stop stop-color=\"#29ADC2\"/><stop offset=\"1\" stop-color=\"#64ECD2\"/></linearGradient></defs>\n";
    auto box=[&](double x,double y,double width,double height,View color,int corner){
        s<<"<rect x=\""<<x<<"\" y=\""<<y<<"\" width=\""<<width<<"\" height=\""<<height
         <<"\" rx=\""<<corner<<"\" fill=\""<<color<<"\"/>\n";
    };
    auto label=[&](int x,int y,int px,View value,View color,int weight=550,View align="start"){
        s<<"<text x=\""<<x<<"\" y=\""<<y<<"\" font-size=\""<<px<<"\" font-weight=\""<<weight
         <<"\" fill=\""<<color<<"\" text-anchor=\""<<align<<"\">"<<value<<"</text>\n";
    };
    box(0,0,w,h,"url(#shade)",28);
    label(p,phone?43:48,phone?23:24,run.title,green,690);
    label(w-p,phone?43:48,phone?22:23,"2 × Strix Halo",muted,580,"end");
    label(p,phone?90:100,phone?31:41,title,ink,740);
    label(w-p,phone?90:101,phone?33:47,change(g.edits.all.saving(),ru),green,750,"end");
    auto key=[&](int x,int y,View color,View name){
        box(x,y-15,17,17,color,5);label(x+25,y,phone?22:23,name,muted);
    };
    label(p,phone?137:151,phone?23:25,l("12 edits","12 правок")+"   ·   "+interval(g.edits.all,ru)+l(" s"," с"),ink,640);
    key(phone?p:550,phone?187:150,old,l("Baseline","Исходная"));
    key(phone?263:794,phone?187:150,green,l("Draft edits","Прогноз правок"));
    box(p,head-16,w-2*p,1,"#394762",0);
    u64 largest=0;
    for(const auto& row:groups)largest=std::max(largest,std::max(row.wall[0],row.wall[1]));
    const double scale=double(w-2*p)/double(largest);
    for(size_t i=0;i<groups.size();++i){
        const auto& row=groups[i];
        const int y=head+step*int(i);
        const auto delta=row.saving();
        const auto color=delta>=0?green:warn;
        label(p,y+20,phone?26:27,example(i,ru),ink,610);
        label(phone?p:w-p-167,y+(phone?57:20),phone?24:26,interval(row,ru),muted,560,phone?"start":"end");
        label(w-p,y+20,phone?27:28,change(delta,ru),color,720,"end");
        const int track=y+(phone?72:35);
        box(p,track,row.wall[0]*scale,7,old,4);
        box(p,track+13,row.wall[1]*scale,11,delta>=0?"url(#speed)":warn,6);
    }
    box(p,foot-4,w-2*p,1,"#394762",0);
    label(p,foot+(phone?33:45),phone?21:23,l("Seconds for two prompts per row","Секунды на два запроса в строке"),muted);
    label(phone?p:w-p,foot+(phone?73:45),phone?21:23,l("All 85 outputs matched","Совпали все 85 ответов"),green,640,phone?"start":"end");
    s<<"</svg>\n";
    return s.str();
}
} // namespace st::repeated_edits
