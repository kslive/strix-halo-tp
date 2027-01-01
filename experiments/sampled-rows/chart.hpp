// SPDX-License-Identifier: MIT
#pragma once
#include "modes.hpp"
namespace st::sampled_rows {
inline Text chart(const Results& list,bool ru,bool narrow){
    require(!list.empty()&&list.size()<=4,"invalid chart series");
    const int width=narrow?480:1000,edge=narrow?20:36;
    const int top=narrow?113:106,block=narrow?414:296;
    const int height=top+block*int(list.size())+(narrow?110:74);
    auto tr=[ru](View en,View local){return Text(ru?local:en);};
    auto number=[&](double value){return num(value,ru,2);};
    constexpr View mint="#54e3cf",white="#f5f7ff",sky="#bac8e3",orange="#ffa575",
                   muted="#879ac0",lilac="#c1b2ff",track="#29344d";
    std::ostringstream s;
    auto text=[&](int x,int y,int size,int weight,View color,View content,View anchor="start"){
        s<<"<text x=\""<<x<<"\" y=\""<<y<<"\" fill=\""<<color<<"\" font-size=\""<<size
         <<"\" font-weight=\""<<weight<<"\" text-anchor=\""<<anchor<<"\">"<<escape_xml(content)<<"</text>\n";
    };
    auto rect=[&](int x,int y,int w,int h,int radius,View color){
        s<<"<rect x=\""<<x<<"\" y=\""<<y<<"\" width=\""<<w<<"\" height=\""<<h
         <<"\" rx=\""<<radius<<"\" fill=\""<<color<<"\"/>\n";
    };
    auto title=tr("Qwen sampling","Семплирование Qwen");
    s<<"<svg xmlns=\"http://www.w3.org/2000/svg\" role=\"img\" width=\""<<width<<"\" height=\""<<height
     <<"\" viewBox=\"0 0 "<<width<<" "<<height<<"\" aria-labelledby=\"head desc\""
     <<" font-family=\"Arial,Helvetica,sans-serif\"><title id=\"head\">"<<title<<"</title>"
     <<"<desc id=\"desc\">"<<tr("Elapsed seconds. Every pair starts with the same random state and produces identical responses.",
        "Время в секундах. В каждой паре совпали начальные состояния генератора и ответы.")<<"</desc>\n";
    rect(0,0,width,height,22,"#101426");
    text(edge,40,narrow?28:32,700,white,title);
    text(width-edge,39,narrow?16:21,700,lilac,"TP2","end");
    text(edge,72,narrow?18:20,500,sky,tr("52 matched pairs per model · seconds","52 пары на модель · время в секундах"));
    if(narrow)text(edge,98,17,500,sky,tr("Matched random starts and outputs","Совпали состояния генератора и ответы"));
    else text(width-edge,72,19,500,sky,tr("Matched random starts and outputs","Совпали состояния генератора и ответы"),"end");
    int y=top;
    for(const auto& m:list){
        const auto& all=m.fixed_rng.at("all");
        const int start=edge+(narrow?16:26),end=width-start;
        rect(edge,y,width-2*edge,block-18,16,"#1a223a");
        text(start,y+36,narrow?21:24,700,white,m.model);
        const auto change=real(all.at("wall_change_pct"));
        text(end,y+36,narrow?21:26,700,change<=0?mint:orange,unit(change,ru),"end");
        const auto before=real(all.at("a").at("wall_s")),after=real(all.at("b").at("wall_s"));
        const auto cap=std::max(before,after);
        const int span=narrow?(end-start-70):422;
        for(int i=0;i<2;++i){
            const auto time=i?after:before;
            const auto color=i?mint:muted;
            const int yy=y+73+i*32;
            const int left=start+26;
            text(start,yy,19,700,color,i?"B":"A");
            rect(left,yy-13,span-26,15,7,track);
            rect(left,yy-13,std::max(1,int((span-26)*time/cap+.5)),15,7,color);
            text(narrow?end:left+span+64,yy+1,19,700,i?mint:sky,number(time),"end");
        }
        const int side=narrow?start:start+549;
        text(side,y+(narrow?234:70),16,600,lilac,
             tr("Reasoning · pairs","Рассуждения · пар"));
        int line=y+(narrow?261:102);
        const auto& limits=m.fixed_rng.at("bootstrap_95").at("wall_change_pct");
        const auto lo=real(limits.at(0)),hi=real(limits.at(1));
        require(lo<=hi && m.open_caps<=4 && m.measured_passes<=48,"invalid chart counts");
        text(start,y+138,17,600,lilac,tr("Time · 95% CI","Время · 95% ДИ"));
        const int right=narrow?end:start+512;
        text(right,y+138,18,600,sky,unit(lo,ru)+" … "+unit(hi,ru),"end");
        text(start,y+168,18,500,sky,tr("Checks passed","Пройдено проверок"));
        text(right,y+168,18,600,white,std::to_string(m.measured_passes)+"/48","end");
        text(start,y+198,18,500,sky,tr("Open responses at the limit","Текст и код на лимите"));
        text(right,y+198,18,600,m.open_caps?orange:sky,std::to_string(m.open_caps)+"/4","end");
        for(Text key:{"D","L","H"}){
            const auto& row=m.fixed_rng.at("modes").at(key);
            const auto a=real(row.at("a").at("wall_s")),b=real(row.at("b").at("wall_s"));
            Text mode=key=="D"?tr("Off","Выкл."):key=="L"?tr("Low","Низк."):tr("High","Выс.");
            text(side,line,narrow?18:17,600,white,mode+" · "+row.at("requests").dump());
            text(end-(narrow?109:94),line,narrow?18:17,500,sky,number(a)+" → "+number(b),"end");
            auto delta=real(row.at("wall_change_pct"));
            text(end,line,narrow?18:17,700,delta<=0?mint:orange,unit(delta,ru),"end");
            line+=31;
        }
        if(!narrow){
            text(side,y+198,17,500,sky,tr("Faster responses","Ускорилось ответов"));
            text(end,y+198,18,600,white,all.at("faster").dump()+"/52","end");
        }
        const int yy=y+block-(narrow?69:71);
        rect(start,yy,end-start,1,1,"#303d57");
        text(start,yy+32,narrow?17:19,600,lilac,tr("Engine · tok/s","Движок · ток/с"));
        text(end,yy+32,narrow?18:21,700,white,number(real(all.at("a").at("decode_tps")))+" → "+
             number(real(all.at("b").at("decode_tps"))),"end");
        y+=block;
    }
    text(edge,y+17,narrow?17:18,500,sky,tr("A · Baseline     B · Sampling patch","A · Контроль      B · Патч семплирования"));
    text(edge,y+46,narrow?16:18,500,sky,tr("44 requests in three modes + 8 controls","44 запроса в трёх режимах и 8 контрольных"));
    if(narrow)text(edge,y+75,16,500,sky,tr("Includes failed answers. Loading excluded.","Ошибки учтены. Загрузка исключена."));
    else text(width-edge,y+46,18,500,sky,tr("Includes failed answers. Loading excluded.","Ошибки учтены. Загрузка исключена."),"end");
    return s.str()+"</svg>\n";
}
} // namespace st::sampled_rows
