// SPDX-License-Identifier: MIT
#pragma once
#include "observations.hpp"
#include "../repeated-edits/results.hpp"

namespace st::edit_cursor {
using repeated_edits::Set;
using repeated_edits::totals;
using repeated_edits::check_gate;
using field_transfer::change;
using field_transfer::interval;

inline std::vector<Set> comparisons(){
    std::vector<Set> result;
    // The original DeepSeek comparison has its own permanent page. Show
    // the latest build pair once when a newer measurement exists.
    bool has_deepseek=false;
    for(const auto& item:series)has_deepseek|=item.alias==repeated_edits::original_profile.alias;
    if(!has_deepseek)result.push_back(repeated_edits::published());
    for(const auto& item:series)result.push_back(read(item));
    std::set<Text> seen;
    for(const auto& run:result){
        require(seen.insert(run.alias).second,"repeated profile in comparison");
        check_gate(totals(run));
    }
    return result;
}

// Leave out the two inputs for each edit type together. This describes the
// sensitivity of the result to the task mix, not uncertainty over new sessions.
struct EditRange {
    unsigned wins=0,both=0;
    double smallest=0,largest=0;
    std::array<double,2> first_ms{};
};
inline EditRange influence(const Set& run){
    std::map<Text,std::array<u64,2>> times;
    std::map<Text,unsigned> faster,orders;
    std::array<u64,2> all{},first{};
    for(const auto& z:run.samples){
        if(!z.task.starts_with("sync_"))continue;
        require(z.order<2&&z.replies[0].same(z.replies[1]),"incomparable edit samples");
        const auto bit=1U<<z.order;
        require(!(orders[z.task]&bit),"duplicate edit launch order");
        orders[z.task]|=bit;
        faster[z.task]+=z.replies[0].wall>z.replies[1].wall;
        for(size_t j=0;j<2;++j){
            times[z.task][j]+=z.replies[j].wall;
            all[j]+=z.replies[j].wall;
            first[j]+=z.replies[j].first;
        }
    }
    require(times.size()==6,"missing edit types");
    EditRange out;
    std::vector<double> changes;
    for(const auto& [key,t]:times){
        require(orders.at(key)==3&&all[0]>t[0]&&all[1]>t[1],"missing edit order");
        out.wins+=t[1]<t[0];
        out.both+=faster.at(key)==2;
        changes.push_back(100.*(double(all[1]-t[1])/double(all[0]-t[0])-1.));
    }
    const auto [low,high]=std::minmax_element(changes.begin(),changes.end());
    out.smallest=*low;
    out.largest=*high;
    for(size_t j=0;j<2;++j)out.first_ms[j]=double(first[j])/12000.;
    return out;
}
inline Text sensitivity(const std::vector<Set>& runs,bool ru){
    const auto l=[=](View a,View b){return Text(ru?b:a);};
    std::ostringstream s;
    s<<l("### How much does one type of edit matter?","### Насколько результат зависит от одного типа правок")<<"\n\n"
     <<l("Each edit type has two inputs. We count wins on total time for each type and wins on both inputs. We then remove each type in turn and report the range of changes in total time for the ten remaining edits. The last column shows mean time to first token on all twelve inputs.",
          "На каждый вид правки приходится два задания. Считаем, на скольких видах правок новая версия быстрее в сумме и на скольких она быстрее в обоих заданиях. Затем по очереди убираем каждый вид правки и показываем диапазон изменений суммарного времени на оставшихся десяти заданиях. В последней колонке дано среднее время до первого токена на всех двенадцати.")<<"\n\n"
     <<l("| Model | Faster in total | Faster on both | Without one type | First token, ms |",
          "| Модель | Быстрее в сумме | Быстрее в обоих | Без одного вида | Первый токен, мс |")
     <<"\n|:--|--:|--:|--:|--:|";
    for(const auto& run:runs){
        const auto a=influence(run);
        s<<"\n| "<<run.title<<" | "<<a.wins<<"/6 | "<<a.both<<"/6 | "
         <<change(-a.smallest,ru)<<" … "<<change(-a.largest,ru)<<" | "
         <<field_transfer::decimal(a.first_ms[0],1,ru)<<" → "
         <<field_transfer::decimal(a.first_ms[1],1,ru)<<" |";
    }
    return s.str();
}

inline Text summary(const std::vector<Set>& runs,bool ru){
    auto l=[=](View a,View b){return Text(ru?b:a);};
    std::ostringstream s;
    s<<l("| Model | 12 edits, s | Change | 10 controls | 63 mixed prompts | All 85 | Passed |",
         "| Модель | 12 правок, с | Изменение | 10 контрольных | 63 обычных | Все 85 | Верно |")
     <<"\n|:--|--:|--:|--:|--:|--:|--:|";
    for(const auto& run:runs){
        const auto g=totals(run);
        check_gate(g);
        s<<"\n| "<<run.title<<" | "<<interval(g.edits.all,ru)<<" | "<<change(g.edits.all.saving(),ru)
         <<" | "<<change(g.controls.all.saving(),ru)<<" | "<<change(g.general.all.saving(),ru)
         <<" | "<<change(g.combined.all.saving(),ru)<<" | "<<g.combined.all.ok<<"/85 |";
    }
    return s.str()+"\n\n"+sensitivity(runs,ru);
}

inline Text comparison(const std::vector<Set>& runs,bool ru,bool phone){
    require(!runs.empty()&&runs.size()<=8,"unknown number of edit profiles");
    const auto l=[=](View a,View b){return Text(ru?b:a);};
    constexpr View ink="#F7FAFF",muted="#B5C8E7",base="#8FA7CD",fast="#63E8CF",warm="#FFB084";
    const int w=phone?620:1160,p=phone?29:48,head=phone?209:181,step=phone?159:112;
    const int foot=head+step*static_cast<int>(runs.size()),h=foot+(phone?105:82);
    const auto title=l("Time on 12 edits","Время на 12 правок");
    std::ostringstream s;
    s<<"<svg xmlns=\"http://www.w3.org/2000/svg\" width=\""<<w<<"\" height=\""<<h
     <<"\" viewBox=\"0 0 "<<w<<" "<<h<<"\" role=\"img\" font-family=\"Arial, sans-serif\">\n"
     <<"<title>"<<title<<"</title>\n"
     <<"<defs><linearGradient id=\"shade\" x2=\"0.7\" y2=\"1\"><stop stop-color=\"#101C30\"/>"
       "<stop offset=\"1\" stop-color=\"#17172A\"/></linearGradient><linearGradient id=\"speed\">"
       "<stop stop-color=\"#2CB4D1\"/><stop offset=\"1\" stop-color=\"#63E8CF\"/></linearGradient></defs>\n";
    auto box=[&](double x,double y,double width,double height,View color,int corner){
        s<<"<rect x=\""<<x<<"\" y=\""<<y<<"\" width=\""<<width<<"\" height=\""<<height
         <<"\" rx=\""<<corner<<"\" fill=\""<<color<<"\"/>\n";
    };
    auto label=[&](int x,int y,int px,View value,View color,int weight=550,View align="start"){
        s<<"<text x=\""<<x<<"\" y=\""<<y<<"\" font-size=\""<<px<<"\" font-weight=\""<<weight
         <<"\" fill=\""<<color<<"\" text-anchor=\""<<align<<"\">"<<value<<"</text>\n";
    };
    box(0,0,w,h,"url(#shade)",28);
    label(p,phone?45:52,phone?22:24,l("Repeated edits","Повторяющиеся правки"),fast,690);
    label(w-p,phone?45:52,phone?21:24,"2 × Strix Halo",muted,580,"end");
    label(p,phone?99:108,phone?39:45,title,ink,740);
    auto key=[&](int x,View color,View name){
        box(x,phone?138:133,17,17,color,5);
        label(x+25,phone?154:149,phone?22:23,name,muted);
    };
    key(p,base,l("Before","До"));
    key(p+(phone?153:202),fast,l("Edit prediction","Прогноз правок"));
    if(!phone)label(w-p,149,23,l("Seconds · lower is better","Секунды · меньше лучше"),muted,550,"end");
    u64 largest=0;
    for(const auto& run:runs){
        const auto g=totals(run);
        check_gate(g);
        largest=std::max(largest,std::max(g.edits.all.wall[0],g.edits.all.wall[1]));
    }
    require(largest>0,"empty edit timer");
    const double scale=double(w-2*p)/double(largest);
    for(size_t i=0;i<runs.size();++i){
        const int y=head+step*int(i);
        const auto g=totals(runs[i]);
        const auto& t=g.edits.all;
        label(p,y+20,phone?25:28,runs[i].title,ink,640);
        label(w-p,y+20,phone?26:29,change(t.saving(),ru),fast,710,"end");
        const auto time=interval(t,ru)+l(" s"," с");
        label(phone?p:w-p-175,y+(phone?55:20),phone?23:26,time,muted,580,phone?"start":"end");
        const int track=y+(phone?71:36);
        box(p,track,t.wall[0]*scale,7,base,4);
        box(p,track+13,t.wall[1]*scale,11,"url(#speed)",6);
        const int info=track+(phone?57:53);
        const auto gen=g.general.all.saving();
        const auto ordinary=l("63 mixed prompts","63 обычных запроса")+"  "+change(gen,ru);
        label(p,info,phone?21:22,ordinary,gen<-.005?warm:muted,540);
        label(w-p,info,phone?21:22,l("Passed ","Верно ")+std::to_string(g.combined.all.ok)+"/85",muted,550,"end");
    }
    box(p,foot-4,w-2*p,1,"#394762",0);
    label(p,foot+(phone?34:45),phone?21:23,l("Identical outputs on all 85 pairs","Все 85 ответов совпали"),fast,640);
    label(phone?p:w-p,foot+(phone?73:45),phone?21:23,l("Times include incorrect answers","Учтено и время ошибочных ответов"),muted,540,phone?"start":"end");
    s<<"</svg>\n";
    return s.str();
}
} // namespace st::edit_cursor
