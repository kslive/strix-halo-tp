// SPDX-License-Identifier: MIT
#pragma once
#include "common.hpp"
namespace st::compare {
inline Text chart(const Json& report,bool ru,bool phone){
    require(report.at("paired")==true,"unmatched runs cannot produce a speed comparison");
    const auto& all=report.at("all");
    auto tr=[ru](View en,View local){return Text(ru?local:en);};
    auto number=[ru](double x){
        Text t=fixed(std::abs(x)<.005?0:x,2);
        if(ru)std::replace(t.begin(),t.end(),'.',',');
        return t;
    };
    auto pct=[&](double v){return (v>=.005?"+":"")+number(v)+"%";};
    const int w=phone?500:1000,edge=phone?20:36;
    const int top=phone?143:123,card=phone?217:216,step=card+14;
    const int h=top+step*2+(phone?105:78);
    const int x=2*edge;
    constexpr View mint="#54e3cf",white="#f5f7ff",sky="#b3c1dc",violet="#bdadff",
                   muted="#899cc2",orange="#ff9e71";
    std::ostringstream s;
    auto text=[&](int left,int y,int size,int weight,View color,View t,View anchor="start"){
        s<<"<text x=\""<<left<<"\" y=\""<<y<<"\" fill=\""<<color<<"\" font-size=\""<<size
         <<"\" font-weight=\""<<weight<<"\" text-anchor=\""<<anchor<<"\">"<<escape_xml(t)<<"</text>\n";
    };
    auto rect=[&](int left,int y,int width,int height,int r,View fill){
        s<<"<rect x=\""<<left<<"\" y=\""<<y<<"\" width=\""<<width<<"\" height=\""<<height
         <<"\" rx=\""<<r<<"\" fill=\""<<fill<<"\"/>\n";
    };
    auto title=str(report.at("model"));
    const auto n=std::to_string(count(all.at("requests")));
    const bool sampling=report.contains("modes");
    require(n==(sampling?"52":"56"),"unexpected comparison size");
    auto desc=n+tr(" paired requests. A is the baseline. B is the trial.",
                   " пар запросов. A означает контроль. B означает проверяемую версию.");
    s<<"<svg xmlns=\"http://www.w3.org/2000/svg\" role=\"img\" width=\""<<w<<"\" height=\""<<h
     <<"\" viewBox=\"0 0 "<<w<<" "<<h<<"\" aria-labelledby=\"head desc\""
     <<" font-family=\"Arial,Helvetica,sans-serif\"><title id=\"head\">"<<escape_xml(title)<<"</title>"
     <<"<desc id=\"desc\">"<<escape_xml(desc)<<"</desc>\n";
    rect(0,0,w,h,22,"#101426");
    text(edge,35,16,700,mint,sampling?tr("STRIX HALO   /   SAMPLING","STRIX HALO   /   СЕМПЛИРОВАНИЕ"):"STRIX HALO   /   TP2");
    text(w-edge,35,16,600,sky,"AB  +  BA","end");
    text(edge,phone?77:75,phone?27:33,700,white,title);
    auto ok=std::to_string(count(all.at("a").at("passed")))+"/"+n;
    text(edge,phone?107:105,phone?18:19,500,sky,tr(n+" matched pairs","Совпали "+n+" пар")+"   ·   "+tr("Passed ","Верны ")+ok);
    for(int j=0;j<2;++j){
        const int y=top+j*step;
        const Text key=j?"wall_s":"decode_tps";
        const Text metric=j?"wall_change_pct":"decode_change_pct";
        const double a=real(all.at("a").at(key)),b=real(all.at("b").at(key));
        const auto delta=real(all.at(metric));
        const auto& ci=report.at("bootstrap_95").at(metric);
        auto low=real(ci.at(0)),high=real(ci.at(1));
        const auto fill=low<=0&&high>=0?violet:((j?delta<0:delta>0)?mint:orange);
        const int end=w-x;
        rect(edge,y,w-2*edge,card,18,"#1b223a");
        text(x,y+36,phone?21:24,700,white,j?tr("Total time, s","Общее время, с"):tr("Decode, tok/s","Генерация, ток/с"));
        text(end,y+36,phone?24:27,700,fill,pct(delta),"end");
        const int left=x+32,width=end-left-(phone?95:125);
        for(int variant=0;variant<2;++variant){
            const auto v=variant?b:a;
            const auto color=variant?mint:muted;
            const auto size=std::max(1,int(std::round(width*v/std::max(a,b))));
            int cy=y+76+variant*39;
            rect(left,cy-14,width,16,8,"#303a55");
            rect(left,cy-14,size,16,8,color);
            text(x,cy,20,700,variant?mint:sky,variant?"B":"A");
            text(end,cy+1,phone?20:23,700,variant?mint:sky,number(v),"end");
        }
        const int font=phone?17:19;
        text(x,y+159,font,500,sky,"AB  "+pct(real(report.at("ab").at(metric)))+
                              "   ·   BA  "+pct(real(report.at("ba").at(metric))));
        text(x,y+192,font,600,white,tr("95% interval","95%-й интервал")+"    "+pct(low)+"  …  "+pct(high));
    }
    const int base=top+2*step;
    text(edge,base+23,phone?17:18,500,sky,tr("A · Baseline      B · Trial","A · Контроль      B · Новая версия"));
    text(edge,base+50,phone?16:17,500,sky,tr("Total time includes prompt processing.","Время включает обработку запроса."));
    if(phone)text(edge,base+77,16,500,sky,tr("Warm-up and loading excluded.","Прогрев и загрузка исключены."));
    else text(w-edge,base+23,18,500,sky,tr("Warm-up and loading excluded.","Прогрев и загрузка исключены."),"end");
    return s.str()+"</svg>\n";
}
}  // namespace st::compare
