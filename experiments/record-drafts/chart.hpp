// SPDX-License-Identifier: MIT
#pragma once
#include "study.hpp"

namespace st::fields {
struct Summary {
    u64 wall=0,passed=0,forty=0,hits=0,offers=0,out=0;
    std::vector<double> speed,net;
    void append(const Reply& r){
        wall+=r.elapsed;passed+=r.passed;forty+=r.passed&&r.effective()>=40;
        hits+=r.hits;offers+=r.offers;out+=r.tokens;
        speed.push_back(r.rate());net.push_back(r.effective());
    }
};
using AB=std::array<Summary,2>;
inline AB totals(const std::vector<Pair>& trials,size_t start,size_t stop){
    require(start<stop&&stop<=names().size(),"invalid group");
    AB out;
    for(const auto& p:trials)for(size_t i=start;i<stop;++i){
        out[0].append(p.control[i]);out[1].append(p.fields[i]);
    }
    return out;
}
inline Text headline(const std::vector<Pair>& data,bool ru){
    require(data.size()==2,"expected both orders in the record summary");
    const auto t=totals(data,0,6);
    auto range=[&](auto field){
        return edits::decimal(median(t[0].*field),2,ru)+" → "+edits::decimal(median(t[1].*field),2,ru);
    };
    const auto count=std::to_string(t[1].passed)+"/"+std::to_string(t[1].speed.size());
    const auto rate=range(&Summary::speed),net=range(&Summary::net);
    if(ru)return "На 12 преобразованиях медиана скорости выдачи составила **"+rate+" ток/с**. С учётом чтения запроса **"+net+
        " ток/с**. Пройдено "+count+" проверок.";
    return "On 12 transformations the median decode rate was **"+rate+" tok/s**. Including input it was **"+net+
            " tok/s**. The predictor passed "+count+" checks.";
}
inline Text filter_case(const std::vector<Pair>& data,bool ru){
    require(data.size()==2&&data[0].trace,"expected the measured audit pass");
    const auto& base=data[0].control[6];
    const auto& fast=data[0].fields[6];
    require(base.task=="flagged"&&fast.task==base.task,"missing filter control");
    const auto result=std::to_string(fast.field_hits)+"/"+std::to_string(fast.field_offers);
    auto before=edits::duration(base.elapsed,ru),after=edits::duration(fast.elapsed,ru);
    return ru?"При фильтрации часть строк пропускается. В первом прогоне GLM приняла "+result+
        " предложенных по полям токенов. Время на этот запрос с учётом ввода составило "+before+" → "+after+" с.":
        "Filtering drops rows and breaks the pattern. In the first run GLM accepted "+result+
        " tokens from the field predictor. Time including input was "+before+" → "+after+" s.";
}
inline Text table(const std::vector<Pair>& data,bool ru){
    const auto fmt=[=](double x){return edits::decimal(x,2,ru);};
    std::ostringstream s;
    s<<(ru?"| Серия | Режим | Верно | Выход | Выдача, ток/с | С вводом, ток/с | От 40 с вводом и верно | Время, с |\n":
            "| Set | Mode | Pass | Output | Decode, tok/s | With input, tok/s | ≥ 40 with input and passed | Time, s |\n")
     <<"|:--|:--|--:|--:|--:|--:|--:|--:|\n";
    for(size_t group=0;group<3;++group){
        const auto first=group==0?0:group==1?6:9;
        const auto last=group==0?6:group==1?9:11;
        const auto stats=totals(data,first,last);
        const Words label=ru?Words{"Преобразования","Проверки","Свободный ответ"}:
                             Words{"Transformations","Controls","Open replies"};
        for(size_t j=0;j<2;++j){
            const auto& row=stats[j];
            auto mark=[&](u64 count){return group==2?Text("—"):std::to_string(count)+"/"+std::to_string(row.speed.size());};
            s<<"| "<<label[group]<<" | "<<(j?"fields":"sampled")<<" | "<<mark(row.passed)<<" | "<<row.out<<" | "
             <<fmt(median(row.speed))<<" | "<<fmt(median(row.net))<<" | "<<mark(row.forty)
             <<" | "<<edits::duration(row.wall,ru)<<" |\n";
        }
    }
    return s.str();
}
inline Text chart(const std::vector<Pair>& data,bool ru,bool narrow){
    require(data.size()==2,"expected two matched trials");
    const auto tr=[&](View a,View b){return Text(ru?b:a);};
    const auto val=[&](double v){return edits::decimal(v,2,ru);};
    const auto title=tr("GLM-5.4 · Structured output","GLM-5.4 · Вывод по структуре");
    const auto desc=tr("Median speed including input on two batches of 68 records per task. The indicator marks 40 tokens per second.",
                       "Медиана скорости с вводом на двух наборах по 68 записей. Отметка показывает 40 токенов в секунду.");
    constexpr View bg="#101426",ink="#f2f6ff",muted="#b3c2db",old="#91a2c6",fresh="#55dfcf",mark="#ffb57e",track="#29344d";
    const int w=narrow?544:1120;
    const int x=narrow?24:40,right=w-x;
    const int gap=narrow?114:79,base=narrow?213:207;
    const int h=base+6*gap+(narrow?50:58);
    std::ostringstream s;
    auto txt=[&](int a,int y,int size,int weight,View color,View value,View side="start"){
        s<<"<text x=\""<<a<<"\" y=\""<<y<<"\" font-size=\""<<size<<"\" font-weight=\""<<weight
         <<"\" text-anchor=\""<<side<<"\" fill=\""<<color<<"\">"<<escape_xml(value)<<"</text>\n";
    };
    auto rect=[&](int a,int y,int dx,int dy,int r,View fill){
        s<<"<rect x=\""<<a<<"\" y=\""<<y<<"\" width=\""<<dx<<"\" height=\""<<dy<<"\" rx=\""<<r
         <<"\" fill=\""<<fill<<"\"/>\n";
    };
    s<<"<svg xmlns=\"http://www.w3.org/2000/svg\" role=\"img\" width=\""<<w<<"\" height=\""<<h
     <<"\" viewBox=\"0 0 "<<w<<" "<<h<<"\" aria-labelledby=\"head desc\" font-family=\"Arial,Helvetica,sans-serif\">"
     <<"<title id=\"head\">"<<title<<"</title><desc id=\"desc\">"<<desc<<"</desc>\n";
    rect(0,0,w,h,26,bg);
    txt(x,48,narrow?28:36,700,ink,title);
    txt(x,86,narrow?20:23,500,muted,tr("Including input · 68 rows · tok/s","С учётом ввода · 68 строк · ток/с"));
    txt(x,125,21,600,old,tr("Before","До"));
    txt(x+(narrow?111:140),125,21,600,fresh,tr("Inferred fields","С полями"));
    txt(right,125,21,600,mark,tr("Target 40","Цель 40"),"end");
    txt(x,164,narrow?19:21,500,muted,tr("Each bar is the median of two replies.","Каждая полоса — медиана двух ответов."));
    const Words titles={"C++ · constexpr","TypeScript · "+tr("events","события"),"TSV → JSON",
                        tr("List → JSON","Список → JSON"),"SQL · INSERT","C++ · switch"};
    double roof=44;
    for(const auto& trial:data)for(size_t k=0;k<6;++k)
        roof=std::max({roof,trial.control[k].effective(),trial.fields[k].effective()});
    const int begin=narrow?x:318,len=right-begin-97;
    auto length=[&](double value){return int(std::lround(len*value/roof));};
    for(size_t k=0;k<6;++k){
        const auto ab=totals(data,k,k+1);
        const auto y=base+int(k)*gap;
        const bool ok=ab[0].passed==2&&ab[1].passed==2;
        txt(x,y+(narrow?0:16),narrow?23:22,600,ink,titles[k]);
        if(!ok)txt(narrow?right:x,y+(narrow?0:42),18,600,mark,tr("Check failed","Есть ошибка"),narrow?"end":"start");
        const auto top=y+(narrow?19:-13);
        for(int j:{0,1}){
            const auto barY=top+29*j;
            const auto color=j?fresh:old;
            const double n=median(ab[j].net);
            rect(begin,barY,len,12,6,track);
            rect(begin,barY,std::max(1,length(n)),12,6,color);
            txt(right,barY+14,21,700,color,val(n),"end");
        }
        rect(begin+length(40)-1,top-5,3,51,1,mark);
    }
    txt(x,h-31,narrow?18:20,500,muted,tr("IQ2 · One request at a time · Two Strix Halo","IQ2 · Один запрос за раз · Две Strix Halo"));
    s<<"</svg>\n";
    return s.str();
}
} // namespace st::fields
