// SPDX-License-Identifier: MIT
#pragma once
#include "startup.hpp"

namespace st::upload {
inline Text chart(const Rows& rows,bool ru,bool narrow){
    const int w=narrow?560:1120;
    const int h=narrow?690:438;
    const int panel=narrow?512:518;
    const int pad=narrow?20:26;
    const auto unit=ru?" с":" s";
    auto tr=[=](View a,View b){return Text(ru?b:a);};
    auto title=tr("GLM-5.4 · Server startup","GLM-5.4 · Запуск сервера");
    const auto info=tr("Four starts per setting. Shorter bars mean less time waiting.",
                       "Четыре запуска на режим. Короче полоса — меньше ожидание.");
    constexpr View paper="#101426",ink="#f2f6ff",gray="#b3c2db",first="#93a9d8",accent="#55dfcf";
    std::ostringstream s;
    auto txt=[&](int x,int y,int size,int weight,View color,View value,View side="start"){
        s<<"<text x=\""<<x<<"\" y=\""<<y<<"\" font-size=\""<<size<<"\" font-weight=\""<<weight
         <<"\" text-anchor=\""<<side<<"\" fill=\""<<color<<"\">"<<escape_xml(value)<<"</text>\n";
    };
    auto rect=[&](int x,int y,int dx,int dy,int r,View fill){
        s<<"<rect x=\""<<x<<"\" y=\""<<y<<"\" width=\""<<dx<<"\" height=\""<<dy<<"\" rx=\""<<r
         <<"\" fill=\""<<fill<<"\"/>\n";
    };
    s<<"<svg xmlns=\"http://www.w3.org/2000/svg\" role=\"img\" width=\""<<w<<"\" height=\""<<h
     <<"\" viewBox=\"0 0 "<<w<<" "<<h<<"\" aria-labelledby=\"head desc\" font-family=\"Arial,Helvetica,sans-serif\">"
     <<"<title id=\"head\">"<<title<<"</title><desc id=\"desc\">"<<info<<"</desc>\n";
    rect(0,0,w,h,26,paper);
    txt(narrow?26:36,narrow?44:54,narrow?29:36,700,ink,title);
    txt(narrow?26:36,narrow?78:90,narrow?20:22,500,gray,
        tr("Two GPUs · Median of four starts","Две GPU · Медиана четырёх запусков"));
    if(!narrow)txt(w-38,53,21,600,accent,tr("Shorter is faster","Меньше времени — лучше"),"end");
    double top=1;
    for(const auto& row:rows)for(const auto& v:row.times)
        top=std::max(top,*std::max_element(v.begin(),v.end()));
    top=std::ceil(top/10.)*10.;
    for(int q:{0,1}){
        const auto& row=rows[q];
        const int x=narrow?24:34+q*534;
        const int y=narrow?104+q*264:121;
        const int left=x+pad,right=x+panel-pad;
        const auto change=row.reduction();
        rect(x,y,panel,249,18,"#1b243d");
        txt(left,y+47,27,700,ink,row.model);
        txt(right,y+47,27,700,change>0?accent:"#ffb886",
            (change<0?"+":"−")+number(std::abs(change),1,ru)+"%","end");
        for(int k:{0,1}){
            const auto time=median(row.times[k]);
            const auto color=k?accent:first;
            const auto label=k?tr("Parallel upload","Две очереди"):tr("Original","Исходный запуск");
            const int pos=y+94+k*82;
            txt(left,pos,22,500,k?ink:gray,label);
            txt(right,pos,24,700,color,number(time,2,ru)+unit,"end");
            rect(left,pos+16,right-left,19,9,"#313e5d");
            rect(left,pos+16,std::max(2,int(std::round((right-left)*time/top))),19,9,color);
        }
    }
    txt(narrow?28:36,h-26,narrow?19:20,500,gray,tr("32K · Q8_0 KV · No draft · Seconds",
                                                 "32K · Кэш Q8_0 · Без черновика · Секунды"));
    s<<"</svg>\n";
    return s.str();
}
} // namespace st::upload
