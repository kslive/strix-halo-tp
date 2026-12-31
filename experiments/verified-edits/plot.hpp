// SPDX-License-Identifier: MIT
#pragma once
#include "table.hpp"
#include <cmath>

namespace st::edits {
inline Text chart(const std::vector<Run>& runs,bool ru,bool narrow){
    require(runs.size()>=2,"missing comparison");
    const int w=narrow?544:1120;
    const int x=narrow?24:40,right=w-x;
    const int stride=narrow?139:93;
    const int h=(narrow?266:251)+stride*static_cast<int>(runs.size());
    const auto time_unit=ru?" с":" s";
    auto tr=[=](View a,View b){return Text(ru?b:a);};
    const auto title=tr("GLM-5.4 · Editing C++","GLM-5.4 · Правка C++");
    const auto desc=tr("Decode speed on two edits. Elapsed time and grades for all six tasks.",
                       "Скорость выдачи на двух правках. Время и оценки по всем шести задачам.");
    constexpr View bg="#101426",ink="#f2f6ff",muted="#b3c2db",fast="#55dfcf";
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
    constexpr View violet="#c5b4ff";
    txt(x,narrow?43:53,narrow?28:36,700,ink,title);
    txt(x,narrow?78:92,narrow?20:22,500,muted,
        tr("IQ2 · After the first token · tok/s","IQ2 · После первого токена · ток/с"));
    txt(x,narrow?116:139,narrow?20:22,600,fast,tr("Greedy · T = 0","Температура 0"));
    txt(narrow?267:325,narrow?116:139,narrow?20:22,600,violet,tr("Sampled · T = 0.8","Температура 0,8"));
    if(!narrow)txt(right,139,22,600,ink,tr("All six tasks","Все шесть задач"),"end");
    double high=1;
    for(const auto& r:runs){
        for(const auto i:{0U,3U})high=std::max(high,r.rows.at(i).rate());
    }
    high=std::ceil(high/5.)*5.;
    int pos=narrow?139:160;
    // Keep the table reference unchanged. Show the initial build first in the chart.
    std::vector<const Run*> order;
    for(const auto& r:runs)if(r.mode=="original")order.push_back(&r);
    for(const auto& r:runs)if(r.mode!="original")order.push_back(&r);
    for(const auto* chosen:order){
        const auto& r=*chosen;
        const auto timing=duration(r.total,ru)+time_unit;
        const auto score=std::to_string(r.passed)+"/6";
        const int row=narrow?pos+34:pos+50;
        rect(x,pos,right-x,stride-10,15,"#1b243d");
        txt(x+16,row,narrow?22:24,600,ink,r.mode);
        txt(right-(narrow?100:109),row,narrow?21:23,600,muted,timing,"end");
        txt(right-18,row,narrow?21:23,700,r.passed==6?ink:"#ffb886",score,"end");
        for(unsigned k:{0U,1U}){
            const auto& item=r.rows.at(k?3U:0U);
            const auto color=k?violet:fast;
            const int a=narrow?x+16:x+235,b=right-(narrow?110:359);
            const int y=pos+(narrow?61:27)+static_cast<int>(k)*(narrow?37:30);
            const auto value=item.rate();
            require(value>=0&&std::isfinite(value),"invalid module rate");
            rect(a,y-7,b-a,14,7,"#313e5d");
            if(value>0)rect(a,y-7,std::max(2,static_cast<int>(std::round((b-a)*value/high))),14,7,color);
            txt(b+92,y+8,narrow?21:23,700,color,value?decimal(value,2,ru):"—","end");
        }
        pos+=stride;
    }
    txt(x,h-72,narrow?19:21,500,muted,tr("Time and score cover all six tasks.","Время и оценка даны за все шесть задач."));
    txt(x,h-38,narrow?19:21,500,muted,tr("Repeated edits · No model load time","Повторяемые правки · Без загрузки весов"));
    s<<"</svg>\n";
    return s.str();
}
} // namespace st::edits
