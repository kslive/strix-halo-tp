// SPDX-License-Identifier: MIT
#pragma once
#include "ingest.hpp"

namespace st::ingest {
inline Text chart(const Results& groups,bool ru,bool narrow){
    const int w=narrow?544:1120;
    const int x=narrow?24:40,right=w-x;
    const int stride=narrow?108:70;
    const int h=(narrow?226:238)+stride*static_cast<int>(groups.size());
    const auto unit=ru?" с":" s";
    auto tr=[=](View a,View b){return Text(ru?b:a);};
    const auto title=tr("GLM-5.4 · Reading 7,375 tokens","GLM-5.4 · Чтение 7 375 токенов");
    const auto desc=tr("Prompt time by microbatch, expert tile and exchange method.",
                       "Время чтения при разных микробатчах, блоках экспертов и способах обмена.");
    constexpr View bg="#101426",ink="#f2f6ff",muted="#b3c2db",stock="#91a5d2",fast="#55dfcf";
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
    txt(x,narrow?44:54,narrow?28:36,700,ink,title);
    txt(x,narrow?79:92,narrow?20:22,500,muted,
        tr("LoopAware IQ2 · 2 GPUs · Fresh prompt","LoopAware IQ2 · 2 GPU · Новый запрос"));
    if(!narrow)txt(right,54,22,600,fast,tr("Less time is better","Меньше времени — лучше"),"end");
    const double base=groups.at({128,0}).mid(&Sample::read);
    double high=1,best=base;
    for(const auto& item:groups){
        const auto v=item.second.mid(&Sample::read);
        high=std::max(high,v);
        best=std::min(best,v);
    }
    high=std::ceil(high/10.)*10.;
    txt(x,narrow?116:136,narrow?20:21,600,ink,
        tr("Time vs. the original block at 128","Время относительно исходного варианта 128"));
    int pos=narrow?136:154;
    for(const auto& [key,g]:groups){
        const double time=g.mid(&Sample::read),change=100*(time/base-1);
        const auto color=time==best?fast:(key.second?"#c5b4ff":stock);
        const auto tile=g.tiles=="off"?tr("Stock","Обычный"):g.tiles=="routed"?Text("32×16"):Text("64×16");
        const auto exchange=g.exchange=="default"?Text():g.exchange=="chunk"?tr(" · 1 frame"," · 1 кадр"):tr(" · 2 frames"," · 2 кадра");
        const auto mode=std::to_string(key.first)+" · "+tile+exchange;
        const auto trend=key==Keys{128,0}?tr("Base","База"):(change>0?"+":change<0?"−":"")+number(std::abs(change),1,ru)+"%";
        const int row=narrow?pos+36:pos+39;
        rect(x,pos,right-x,stride-9,15,time==best?"#16333f":"#1b243d");
        txt(x+16,row,narrow?21:23,600,ink,mode);
        txt(right-(narrow?15:160),row,23,700,color,number(time,2,ru)+unit,"end");
        txt(right-(narrow?15:20),narrow?pos+79:row,narrow?21:23,700,change>0?"#ffb886":time==best?fast:muted,trend,"end");
        const int bar=narrow?x+16:x+330,span=right-bar-(narrow?130:302);
        const auto y=narrow?pos+65:pos+23;
        rect(bar,y,span,16,8,"#313e5d");
        rect(bar,y,std::max(2,static_cast<int>(std::round(span*time/high))),16,8,color);
        pos+=stride;
    }
    txt(x,h-25,narrow?19:21,500,muted,tr("32K · Q8_0 KV · No draft · Seconds",
                                         "32K · Кэш Q8_0 · Без черновика · Секунды"));
    s<<"</svg>\n";
    return s.str();
}
} // namespace st::ingest
