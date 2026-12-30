// SPDX-License-Identifier: MIT
// Charts use elapsed request time. Pooled decode rate has its own column in the tables.
#include "drafts.hpp"
#include <sstream>
namespace st::drafts {
namespace {
Text label(bool ru, View en, View local){return Text(ru?local:en);}
Text num(double value,bool ru,int digits=2){
    auto s=fixed(value,digits);
    if(ru)std::replace(s.begin(),s.end(),'.',',');
    return s;
}
Text delta(double n,bool ru){return (n>0?"+":"")+num(n,ru,1)+"%";}
constexpr View chalk="#F6F7FF",muted="#B6C1D9",mint="#54E8D0",coral="#FF9667";
struct Canvas {
    std::ostringstream s;
    void text(int x,int y,int size,View value,View fill=chalk,int weight=500,View anchor="start",bool mono=false){
        s<<"<text x=\""<<x<<"\" y=\""<<y<<"\" font-size=\""<<size<<"\" fill=\""<<fill
         <<"\" font-weight=\""<<weight<<"\" text-anchor=\""<<anchor<<"\"";
        if(mono)s<<" font-family=\"ui-monospace,Menlo,Consolas,monospace\"";
        s<<">"<<value<<"</text>\n";
    }
    void rect(double x,double y,double w,double h,View fill,double r=0){
        s<<"<rect x=\""<<x<<"\" y=\""<<y<<"\" width=\""<<w<<"\" height=\""<<h
         <<"\" rx=\""<<r<<"\" fill=\""<<fill<<"\"/>\n";
    }
    // A compact illustration of independent drafts entering the target verifier.
    void tiles(int x,int y){
        s<<"<g transform=\"translate("<<x<<" "<<y<<")\">";
        for(int i=0;i<4;i++){
            int top=12+40*i;
            s<<"<path d=\"M 0 "<<top<<" H "<<74+8*(3-i)
             <<" Q "<<84+8*(3-i)<<" "<<top<<" 120 "<<72<<" H 201\" stroke=\"#52709B\" stroke-width=\"2\" fill=\"none\"/>";
            for(int j=0;j<4;++j){
                rect(j*22,top-8,16,16,j<=i?"#5AEAD1":"#2F4865",4);
            }
        }
        for(int j=0;j<3;++j)rect(127+j*14,39-j*7,52,80,j==0?"#364871":j==1?"#656BBB":"url(#plate)",10);
        s<<"<path d=\"m168 64 10 10 17 -21\" fill=\"none\" stroke=\"#131831\" stroke-width=\"6\" stroke-linecap=\"round\" stroke-linejoin=\"round\"/>";
        s<<"<path d=\"M 207 65 h 131\" stroke=\"#4C827F\" stroke-width=\"2\"/>";
        for(int j=0;j<5;++j)rect(220+j*25,56,18,18,"#66F3D0",4);
        s<<"</g>\n";
    }
};
}
Text summary(const List& list,bool ru){
    const auto& m=list.front();
    const auto& t=m.at("tools-passed");
    const auto& all=m.at("all");
    auto sec=[&](double v){return num(v,ru)+label(ru," s"," с");};
    std::ostringstream s;
    s<<label(ru,"**Muse Glimmer** completed ","**Muse Glimmer** выполнила ")
     <<t.n<<label(ru," successful tool requests in "," успешных запросов с инструментами за ")
     <<"**"<<sec(t.patch.seconds)<<"**"<<label(ru," instead of "," вместо ")<<sec(t.base.seconds)
     <<" ("<<num(t.speedup(),ru)<<"×). "
     <<label(ru,"Over the entire suite, the time for ","На всей серии из ")<<all.n
     <<label(ru," responses fell by **"," запросов время сократилось на **")<<num(all.saved(),ru,1)<<"%**. "
     <<label(ru,"Every output matched the original, including ","Все ответы совпали с исходными, включая ")
     <<all.n-all.ok<<label(ru," failed checks."," ошибок.");
    return s.str();
}
Text table(const List& list,bool ru){
    std::ostringstream out;
    for(const auto& item:list){
        const auto& all=item.at("all");
        out<<"### "<<item.model<<"\n\n";
        out<<label(ru,"Paired responses","Пар ответов")<<" **"<<all.n<<"/"<<all.n<<"**"
           <<"  ·  "<<label(ru,"Passed in both builds","Прошли в обеих сборках")<<" **"<<all.ok<<"/"<<all.n<<"**"
           <<"  ·  ["<<label(ru,"Measurements","Замеры")<<"](results/"<<item.id<<".json)\n\n";
        out<<label(ru,
            "| Requests | Pass | Total seconds | Time saved | Decode tok/s | First event, ms | Faster |\n",
            "| Запросы | Пройдено | Всего, с | Экономия | Генерация, т/с | Первое событие, мс | Быстрее |\n")
           <<"| :-- | --: | --: | --: | --: | --: | --: |\n";
        auto row=[&](View key,View title){
            if(!item.parts.contains(Text(key)))return;
            auto& g=item.at(Text(key));
            auto range=[&](double x,double y,int d=2){return num(x,ru,d)+" → "+num(y,ru,d);};
            out<<"| "<<title<<" | "<<g.ok<<"/"<<g.n<<" | "<<range(g.base.seconds,g.patch.seconds)
               <<" | "<<num(g.saved(),ru,1)<<"% | "<<range(g.base.rate(),g.patch.rate(),1)
               <<" | "<<range(g.base.median_first()*1000,g.patch.median_first()*1000,0)
               <<" | "<<g.wins<<"/"<<g.n<<" |\n";
        };
        row("all",label(ru,"All responses","Все ответы"));
        row("AB",label(ru,"Original first","Сначала исходная"));
        row("BA",label(ru,"Patch first","Сначала патч"));
        row("passed",label(ru,"Passed only","Только успешные"));
        row("tools-passed",label(ru,"Tools, passed","Инструменты, успешные"));
        row("data-passed",label(ru,"Data and edits, passed","Данные и правки, успешные"));
        row("open-passed",label(ru,"Open generation, nonempty","Свободный текст и код"));
        row("checks",label(ru,"Short checks","Короткие проверки"));
        out<<"\n"<<label(ru,"Same failures in both builds","Общие ошибки двух сборок")<<" ";
        int failures=0;
        for(const auto& [key,group]:item.parts){
            if(!key.ends_with("-task")||group.n==group.ok)continue;
            if(failures++)out<<", ";
            out<<"\x60"<<key.substr(0,key.size()-5)<<"\x60 ("<<group.n-group.ok<<"/"<<group.n<<")";
        }
        if(!failures)out<<label(ru,"none","нет");
        out<<".\n\n";
    }
    return out.str();
}
Text chart(const List& list,bool ru,bool narrow){
    require(!list.empty(),"draft chart has no input");
    const auto& hero=list.front();
    const auto& lead=hero.at("tools-passed");
    const bool solo=list.size()==1;
    std::vector<std::pair<Text,const Pair*>> groups;
    if(solo){
        groups={{label(ru,"Tool calls","Инструменты"),&lead},
                {label(ru,"Data and edits","Данные и правки"),&hero.at("data-passed")},
                {label(ru,"Text and code","Текст и код"),&hero.at("open-passed")},
                {label(ru,"All passing requests","Все успешные"),&hero.at("passed")}};
    }else{
        for(auto& m:list)groups.emplace_back(m.model,&m.at("passed"));
    }
    const int width=narrow?680:1280,margin=narrow?33:51;
    const int first=narrow?380:336,pitch=narrow?144:99;
    const int n=static_cast<int>(groups.size()),foot=first+n*pitch+2,height=foot+(narrow?110:88);
    auto tr=[&](View en,View local){return label(ru,en,local);};
    auto sec=[&](double value){return num(value,ru)+tr(" s"," с");};
    Canvas c;auto& o=c.s;
    auto heading=hero.model+tr(" · tool calls"," · инструменты");
    o<<"<svg xmlns=\"http://www.w3.org/2000/svg\" width=\""<<width<<"\" height=\""<<height
     <<"\" viewBox=\"0 0 "<<width<<" "<<height<<"\" role=\"img\" aria-labelledby=\"t d\" font-family=\"Inter,Arial,sans-serif\">"
     <<"<title id=\"t\">"<<heading<<"</title><desc id=\"d\">"
     <<tr("Average end-to-end seconds for requests passing both checks. Lower is better.",
           "Среднее время в секундах для запросов, прошедших проверку в обеих сборках. Короткая полоса означает быстрый ответ.")
     <<"</desc>\n"
     <<R"(<defs>
<linearGradient id="bg" x2="0.9" y2="0.8"><stop stop-color="#161931"/><stop offset="1" stop-color="#0C1120"/></linearGradient>
<linearGradient id="plate" x2="0.85" y2="0.9"><stop stop-color="#BEAEFF"/><stop offset="1" stop-color="#807EFF"/></linearGradient>
<linearGradient id="fast"><stop stop-color="#278E9B"/><stop offset="1" stop-color="#57EAD1"/></linearGradient>
<linearGradient id="original"><stop stop-color="#BA5451"/><stop offset="1" stop-color="#FFA66B"/></linearGradient>
</defs>)";
    c.rect(0,0,width,height,"url(#bg)",24);
    c.rect(margin,34,13,13,coral,3);c.rect(margin+20,34,13,13,mint,3);
    c.text(margin+48,48,narrow?22:21,tr("VERIFIED DRAFTS   /   TP2","ПРОВЕРКА ЧЕРНОВИКА   /   TP2"),muted,600,"start",true);
    if(!narrow)c.tiles(858,39);
    c.text(margin,104,narrow?31:39,heading,chalk,700);
    c.text(margin,narrow?195:200,narrow?85:94,num(lead.speedup(),ru)+"×",mint,800);
    c.text(narrow?331:397,narrow?151:157,narrow?21:23,tr("TOTAL TIME","ОБЩЕЕ ВРЕМЯ"),muted,600,"start",true);
    c.text(narrow?331:397,narrow?190:199,narrow?29:34,sec(lead.base.seconds)+" → "+sec(lead.patch.seconds),chalk,700);
    c.text(margin,narrow?245:250,narrow?25:24,tr("Successful tool requests","Успешные запросы с вызовами")+" · "+std::to_string(lead.n)+"/"+std::to_string(hero.at("tools").n),muted);
    c.rect(margin,273,width-2*margin,1,"#394460");
    c.text(margin,narrow?315:314,narrow?25:24,tr("Mean time per passing request","Среднее время успешного запроса"),chalk,700);
    int legendY=narrow?353:314;
    for(int i=0;i<2;++i){
        const int x=(narrow?margin:765)+i*(narrow?288:250);
        c.rect(x,legendY-14,22,12,i?mint:coral,3);
        c.text(x+34,legendY,22,i?tr("With patch","С патчем"):tr("Original","Исходная"),muted,600);
    }
    double high=0;
    for(auto& g:groups)high=std::max(high,std::max(g.second->base.seconds,g.second->patch.seconds)/g.second->n);
    for(int k=0;k<n;++k){
        int y=first+pitch*k;
        const auto& [name,pointer]=groups[k];
        const auto& g=*pointer;
        if(k)c.rect(margin,y-2,width-2*margin,1,"#27314A");
        c.text(margin,y+(narrow?34:45),narrow?29:25,name,chalk,700);
        if(!narrow)c.text(margin,y+74,19,tr("Requests · ","Запросы · ")+std::to_string(g.n),muted);
        const int x=narrow?margin:388,track=narrow?461:559,top=y+(narrow?55:23);
        double change=100.0*(g.patch.seconds/g.base.seconds-1.0);
        c.text(width-margin,y+(narrow?34:58),narrow?29:28,delta(change,ru),change<0?mint:coral,700,"end",true);
        for(int j=0;j<2;++j){
            double t=(j?g.patch.seconds:g.base.seconds)/g.n;
            int at=top+j*(narrow?36:31);
            c.rect(x,at,track,18,"#202B41",5);
            c.rect(x,at,track*t/high,18,j?"url(#fast)":"url(#original)",5);
            c.text(x+track+(narrow?138:131),at+18,narrow?26:23,sec(t),j?mint:chalk,600,"end",true);
        }
    }
    c.rect(margin,foot,width-2*margin,1,"#394460");
    size_t pairs=0;for(auto& it:list)pairs+=it.at("all").n;
    auto note=tr("Matched responses · ","Совпадения · ")+std::to_string(pairs)+"/"+std::to_string(pairs);
    c.text(margin,foot+(narrow?42:52),narrow?25:23,note,chalk,600);
    c.text(narrow?margin:width-margin,foot+(narrow?81:52),narrow?21:22,
      tr("Both orders  ·  Zero cached input tokens","Оба порядка  ·  0 токенов из кэша"),
      muted,500,narrow?"start":"end");
    o<<"</svg>\n";
    return o.str();
}
} // namespace st::drafts
