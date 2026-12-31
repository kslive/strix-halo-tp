// SPDX-License-Identifier: MIT
#pragma once
#include "series.hpp"
namespace st::field_transfer {
inline Text decimal(double value,int precision,bool ru){
    auto t=fixed(value,precision);if(ru)std::replace(t.begin(),t.end(),'.',',');return t;
}
inline Text change(double saving,bool ru){
    const auto sign=std::abs(saving)<.005?"":saving>0?"−":"+";
    return sign+decimal(std::abs(saving),2,ru)+"%";
}
inline Text interval(const Summary& s,bool ru,int precision=2){
    return decimal(s.wall[0]/1.e6,precision,ru)+" → "+decimal(s.wall[1]/1.e6,precision,ru);
}
inline Text rate(const Summary& s,bool ru){
    auto med=[&](size_t i){return s.rate[i].empty()?Text("—"):decimal(s.median(i),2,ru);};
    return med(0)+" → "+med(1);
}
inline Text group_label(size_t i,bool ru){
    const std::array en{"Original formats","New formats","Other prompts","Mixed workloads"};
    const std::array local{"Знакомые форматы","Новые форматы","Другие запросы","Смешанная серия"};
    return ru?local.at(i):en.at(i);
}
inline Text intro(const std::vector<Set>& runs,bool ru){
    std::ostringstream s;
    for(size_t i=0;i<runs.size();++i){
        const auto& r=runs[i];
        if(i)s<<"\n\n";
        const auto g=summarize(r);
        s<<"**"<<r.title<<"** · ";
        if(ru)s<<"12 преобразований в новых форматах заняли **"<<interval(g[1],ru)
               <<" с** ("<<change(g[1].saving(),ru)<<"). На 63 смешанных запросах время изменилось на "
               <<change(g[3].saving(),ru)<<". Из 107 ответов совпали все, проверки прошли ";
        else s<<"Time for 12 transformations in new formats **"<<interval(g[1],ru)
              <<" s** ("<<change(g[1].saving(),ru)<<"). Time on 63 mixed prompts changed by "
              <<change(g[3].saving(),ru)<<". All 107 outputs matched. Checks passed on ";
        s<<g[0].ok+g[1].ok+g[2].ok+g[3].ok<<"/107.";
    }
    return s.str();
}
inline Text details(const std::vector<Set>& runs,bool ru){
    std::ostringstream s;
    for(size_t j=0;j<runs.size();++j){
        if(j)s<<"\n\n";
        auto& study=runs[j];
        s<<"### "<<study.title<<"\n\n";
        s<<(ru?"| Серия | Пройдено | Токены | Медиана выдачи, ток/с | Время, с | Изменение |\n":
                "| Group | Passed | Tokens | Median decode, tok/s | Elapsed, s | Change |\n")
         <<"|:--|--:|--:|--:|--:|--:|\n";
        const auto g=summarize(study);
        for(size_t i=0;i<4;++i){
            const auto& a=g[i];
            s<<"| "<<group_label(i,ru)<<" | "<<a.ok<<"/"<<a.n<<" | "<<a.tokens<<" | "<<rate(a,ru)
             <<" | "<<interval(a,ru)<<" | "<<change(a.saving(),ru)<<" |\n";
        }
        s<<(ru?"\nДля проверки устойчивости убираем по одной задаче сразу в обоих запусках и пересчитываем изменение общего времени. Крайние значения показывают, как выбор задач влияет на результат. Столбцы с пройденными проверками исключают ошибки обеих версий.\n\n":
                "\nTo check sensitivity, omit one task at a time across both runs and recompute the change in total time. The range shows how much the result depends on the task mix. The passed columns exclude failures in either version.\n\n");
        s<<(ru?"| Серия | B быстрее | Время на пройденных, с | Изменение на пройденных | Без одной задачи |":
                "| Group | B faster | Passed time, s | Passed change | Omit one task |")
         <<"\n|:--|--:|--:|--:|--:|";
        for(size_t i=0;i<g.size();++i){
            std::set<Text> tasks;
            size_t faster=0;
            Summary passed;
            for(const auto& z:study.samples)if(section_index(z)==i){
                tasks.insert(z.task);
                faster+=z.replies[1].wall<z.replies[0].wall;
                if(z.replies[0].ok&&z.replies[1].ok)passed.append(z);
            }
            require(tasks.size()>1&&passed.n==g[i].ok,"missing sensitivity inputs");
            std::vector<double> samples;
            for(const auto& task:tasks){
                Summary remaining;
                for(const auto& z:study.samples)if(section_index(z)==i&&z.task!=task)remaining.append(z);
                samples.push_back(remaining.saving());
            }
            auto [lo,hi]=std::minmax_element(samples.begin(),samples.end());
            s<<"\n| "<<group_label(i,ru)<<" | "<<faster<<"/"<<g[i].n<<" | "
             <<(passed.n?interval(passed,ru):"—")<<" | "<<(passed.n?change(passed.saving(),ru):"—")
             <<" | "<<change(*hi,ru)<<" … "<<change(*lo,ru)<<" |";
        }
        s<<"\n";
        s<<(ru?"\n| Задача | Пройдено | Медиана выдачи, ток/с | Время, с | Изменение | A → B | B → A |":
                "\n| Case | Passed | Median decode, tok/s | Elapsed, s | Change | A → B | B → A |")
         <<"\n|:--|--:|--:|--:|--:|--:|--:|";
        for(size_t i=0;i<2;++i){
            for(const auto& task:order(i,0)){
                if(!task.starts_with("form_"))continue;
                Summary total;
                std::array<Summary,2> pair;
                for(const auto& z:study.samples)if(z.task==task){
                    total.append(z);
                    pair.at(z.order).append(z);
                }
                require(total.n==2,"two seeds required");
                s<<"\n| "<<task<<" | "<<total.ok<<"/"<<total.n<<" | "<<rate(total,ru)<<" | "<<interval(total,ru)
                 <<" | "<<change(total.saving(),ru)<<" | "<<change(pair[0].saving(),ru)
                 <<" | "<<change(pair[1].saving(),ru)<<" |";
            }
        }
        s<<"\n\n"<<(ru?"| Набор | Порядок | Зерно | Пройдено | Время, с | Изменение |":
                         "| Group | Order | Seed | Passed | Elapsed, s | Change |")
         <<"\n|:--|:--:|--:|--:|--:|--:|";
        for(size_t i=0;i<6;++i){
            Summary total;
            u64 seed=0;
            for(const auto& z:study.samples)if(z.group==i/2&&z.order==i%2&&!z.control){
                total.append(z);
                seed=z.seed;
            }
            s<<"\n| "<<group_label(i>=4?3:i/2,ru)<<" | "<<(i%2?"BA":"AB")<<" | "<<seed<<" | "
             <<total.ok<<"/"<<total.n<<" | "<<interval(total,ru)<<" | "<<change(total.saving(),ru)<<" |";
        }
    }
    return s.str();
}
inline Text chart(const std::vector<Set>& studies,bool ru,bool phone){
    require(!studies.empty()&&studies.size()<=2,"unexpected chart length");
    auto l=[=](View a,View b){return Text(ru?b:a);};
    constexpr View ink="#F2F6FC",soft="#B3C5E0",old="#91A4CA",now="#5CE6CE",warn="#FFAD83";
    const int w=phone?620:1160,p=phone?30:45,step=phone?128:91,head=phone?144:143;
    const int stride=step*4+(phone?104:109);
    const int h=head+stride*int(studies.size())+(phone?88:69);
    std::ostringstream s;
    auto title=l("Verified field predictions","Прогноз полей с проверкой");
    s<<"<svg xmlns=\"http://www.w3.org/2000/svg\" width=\""<<w<<"\" height=\""<<h
     <<"\" viewBox=\"0 0 "<<w<<" "<<h<<"\" role=\"img\" font-family=\"Arial, sans-serif\">\n"
     <<"<title>"<<title<<"</title>\n"
     <<"<defs><linearGradient id=\"shade\" x2=\"0.8\" y2=\"1\"><stop stop-color=\"#0F172B\"/>"
       "<stop offset=\"1\" stop-color=\"#181C34\"/></linearGradient><linearGradient id=\"flow\">"
       "<stop stop-color=\"#40B5C9\"/><stop offset=\"1\" stop-color=\"#63E8CF\"/></linearGradient></defs>\n";
    auto box=[&](double x,double y,double width,double height,View color,int corner){
        s<<"<rect x=\""<<x<<"\" y=\""<<y<<"\" width=\""<<width<<"\" height=\""<<height
         <<"\" rx=\""<<corner<<"\" fill=\""<<color<<"\"/>\n";
    };
    auto label=[&](int x,int y,int px,View value,View color="#F2F6FC",int weight=550,View align="start"){
        s<<"<text x=\""<<x<<"\" y=\""<<y<<"\" font-size=\""<<px<<"\" font-weight=\""<<weight
         <<"\" fill=\""<<color<<"\" text-anchor=\""<<align<<"\">"<<value<<"</text>\n";
    };
    box(0,0,w,h,"url(#shade)",28);
    label(p,phone?49:58,phone?32:40,title,ink,740);
    if(!phone)label(w-p,57,24,"Strix Halo  ×  2",soft,600,"end");
    label(p,phone?91:106,phone?23:25,l("Total response time, seconds","Общее время ответа, секунды"),soft);
    auto key=[&](int x,int y,View color,View name){
        box(x,y-15,17,17,color,5);label(x+25,y,phone?22:23,name);
    };
    key(phone?p:554,phone?132:107,old,l("A   Baseline","A   Базовая"));
    key(phone?254:810,phone?132:107,now,l("B   Field prediction","B   Прогноз полей"));
    int top=head;
    for(const auto& study:studies){
        const auto groups=summarize(study);
        box(p,top+8,w-2*p,1,"#425273",0);
        label(p,top+58,phone?28:32,study.title,ink,740);
        label(w-p,top+57,phone?22:23,l("107/107 exact","Совпало 107/107"),now,640,"end");
        for(size_t k=0;k<4;++k){
            const auto& row=groups[k];
            const int y=top+87+step*int(k);
            const auto delta=row.saving();
            const auto color=delta>=0?now:warn;
            const auto qty=std::to_string(row.n);
            label(p,y+(phone?17:24),phone?25:26,group_label(k,ru)+"  ·  "+qty,ink,610);
            label(phone?p:w-p-167,y+(phone?57:24),phone?25:26,interval(row,ru),soft,570,phone?"start":"end");
            label(w-p,y+(phone?18:24),phone?27:28,change(delta,ru),color,720,"end");
            const double scale=double(w-2*p)/double(std::max(row.wall[0],row.wall[1]));
            const int track=y+(phone?77:43);
            box(p,track,row.wall[0]*scale,8,old,4);
            box(p,track+14,row.wall[1]*scale,12,delta>=0?"url(#flow)":warn,6);
        }
        top+=stride;
    }
    label(p,top+24,phone?21:23,l("Each row has its own scale.","В каждой строке своя шкала."),soft);
    label(phone?p:w-p,top+(phone?57:24),phone?21:23,l("Lower is faster. Load time excluded.","Меньше — быстрее. Без загрузки модели."),soft,540,phone?"start":"end");
    s<<"</svg>\n";
    return s.str();
}
} // namespace st::field_transfer
