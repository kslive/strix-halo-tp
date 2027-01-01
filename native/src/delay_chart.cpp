// SPDX-License-Identifier: MIT
#include "dialogue.hpp"
#include <sstream>
namespace st::dialogue {
namespace {
constexpr View ink="#F6FAFF",faint="#B9C9E1",mint="#5DF4D8",purple="#B5ACFF",gold="#FFAB73";
struct Canvas {
    std::ostringstream s;
    void text(int x,int y,int size,View value,View fill=ink,int weight=500,View anchor="start"){
        s<<"<text x=\""<<x<<"\" y=\""<<y<<"\" font-size=\""<<size<<"\" fill=\""<<fill
         <<"\" font-weight=\""<<weight<<"\" text-anchor=\""<<anchor<<"\">"<<value<<"</text>\n";
    }
    void box(double x,double y,double w,double h,View fill,double r=0){
        s<<"<rect x=\""<<x<<"\" y=\""<<y<<"\" width=\""<<w<<"\" height=\""<<h
         <<"\" rx=\""<<r<<"\" fill=\""<<fill<<"\"/>\n";
    }
    void chat(int x,int y){
        for(int i=0;i<3;i++){
            int t=y+41*i;
            int p=x+((i%2)?72:0);
            box(p,t,197,34,"#2A3B60",12);
            for(int j=0;j<7;++j)box(p+14+24*j,t+9,17,16,j<5?mint:i==1?purple:gold,4);
        }
    }
};
}
Text chart(const List& list,bool ru,bool phone){
    auto l=[=](View en,View local){return Text(ru?local:en);};
    auto num=[=](double n,int places){
        auto t=fixed(n,places);
        if(ru)std::replace(t.begin(),t.end(),'.',',');
        return t;
    };
    Canvas c;
    int w=phone?660:1280,margin=phone?30:48,head=phone?262:301;
    int row=phone?272:172,h=head+row*int(list.size())+(phone?102:82);
    const auto title=l("Time to first text","Время до первого текста");
    const auto desc=l("Median visible latency on direct follow-ups and on branches, with the live session alone and with extra RAM snapshots.",
        "Медиана до первого текста при продолжении и смене ветки. В обоих режимах сервер помнит текущий диалог.");
    c.s<<"<svg xmlns=\"http://www.w3.org/2000/svg\" role=\"img\" width=\""<<w<<"\" height=\""<<h
       <<"\" viewBox=\"0 0 "<<w<<" "<<h<<"\" font-family=\"Inter,Arial,sans-serif\">"
       <<"<title>"<<title<<"</title><desc>"<<desc<<"</desc>\n"
       <<"<defs><linearGradient id=\"bg\" x1=\"0\" y1=\"0\" x2=\"1\" y2=\"1\">"
         "<stop stop-color=\"#1A2041\"/><stop offset=\"1\" stop-color=\"#091926\"/></linearGradient>"
         "<linearGradient id=\"run\"><stop stop-color=\"#319FD0\"/><stop offset=\"1\" stop-color=\"#5DF4D8\"/></linearGradient>"
         "<linearGradient id=\"base\"><stop stop-color=\"#C2624A\"/><stop offset=\"1\" stop-color=\"#FFAB73\"/></linearGradient></defs>";
    c.box(0,0,w,h,"url(#bg)",28);
    c.text(margin,50,22,"STRIX HALO   /   TP2   /   T=0",purple,700);
    c.text(margin,phone?110:121,phone?42:60,title,ink,700);
    c.text(margin,phone?159:171,phone?23:28,l("Medians in seconds. One scale per column.","Медианы в секундах. Своя шкала в столбце."),faint);
    if(!phone)c.chat(w-330,48);
    const int ykey=phone?218:225,mid=phone?317:386;
    c.box(margin,ykey-17,17,17,gold,5);
    c.text(margin+30,ykey,phone?23:26,l("Live only","Текущая ветка"),ink,600);
    c.box(mid,ykey-17,17,17,mint,5);
    c.text(mid+30,ykey,phone?23:26,l("Live + snapshots","Ветка + снимки"),ink,600);
    auto label=[&](bool right){
        return right?l("Branch change · 5","Смена ветки · 5"):l("Direct reply · 9","Продолжение · 9");
    };
    const int left=phone?margin:462,right=phone?350:876,span=phone?280:354;
    if(!phone){
        c.text(margin,277,24,l("Model and RAM limit","Модель и лимит ОЗУ"),purple,600);
        for(bool second:{false,true})c.text(second?right:left,277,24,label(second),purple,600);
    }
    double scales[2]={};
    for(const auto& item:list)for(bool second:{false,true}){
        auto& p=second?item.branch:item.direct;
        scales[second]=std::max({scales[second],p.base.median_first(),p.patch.median_first()});
    }
    require(scales[0]>0 && scales[1]>0,"invalid response time");
    int y=head;
    for(const auto& m:list){
        c.box(margin,y,w-2*margin,2,"#334366");
        c.text(margin,y+(phone?46:74),29,m.model,ink,700);
        const auto info=std::to_string(m.gib)+l(" GiB"," ГиБ");
        if(phone)c.text(w-margin,y+46,24,info,faint,500,"end");
        else c.text(margin,y+114,24,info,faint,500);
        for(bool second:{false,true}){
            const auto& p=second?m.branch:m.direct;
            const int x=second?right:left;
            if(phone)c.text(x,y+91,23,label(second),purple,600);
            for(bool fast:{false,true}){
                const auto t=(fast?p.patch:p.base).median_first();
                const int top=y+(phone?144:50)+(phone?69:70)*int(fast);
                c.text(x,top,phone?31:30,num(t,3)+l(" s"," с"),fast?mint:gold,700);
                c.box(x,top+12,span,13,"#2A3B54",6);
                c.box(x,top+12,span*t/scales[second],13,fast?"url(#run)":"url(#base)",6);
            }
        }
        y+=row;
    }
    c.box(margin,y,w-2*margin,2,"#334366");
    const auto foot=l("Same conversations in both runs.","Одинаковые диалоги в обоих режимах.");
    const auto end=l("Excludes loading and warm-up.","Без загрузки модели и прогрева.");
    if(phone){
        c.text(margin,y+41,23,foot,faint);
        c.text(margin,y+78,23,end,faint);
    }else c.text(margin,y+49,25,foot+" "+end,faint);
    c.s<<"</svg>\n";
    return c.s.str();
}
} // namespace st::dialogue
