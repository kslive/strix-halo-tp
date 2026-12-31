// SPDX-License-Identifier: MIT
#include "startup.hpp"
#include <sstream>
namespace st::startup {
namespace {
constexpr View paper="#F6F7FF",muted="#BCC7DE",ocean="#66F1D1",amber="#FFA079",slate="#283755";
struct Ink {
    std::ostringstream s;
    void text(int x,int y,int size,View value,View fill=paper,int weight=500,View anchor="start"){
        s<<"<text x=\""<<x<<"\" y=\""<<y<<"\" font-size=\""<<size<<"\" fill=\""<<fill
         <<"\" font-weight=\""<<weight<<"\" text-anchor=\""<<anchor<<"\">"<<value<<"</text>\n";
    }
    void rect(double x,double y,double w,double h,View fill,double r=0){
        s<<"<rect x=\""<<x<<"\" y=\""<<y<<"\" width=\""<<w<<"\" height=\""<<h
         <<"\" rx=\""<<r<<"\" fill=\""<<fill<<"\"/>\n";
    }
    void drive(int x,int y){
        for(int j=0;j<2;j++){
            const int z=x+j*122;
            rect(z,y,110,79,"#283654",14);
            rect(z+7,y+7,96,65,"#141D32",9);
            for(int i=0;i<8;i++){
                for(int r=0;r<3;r++)rect(z+13+i*11,y+15+r*13,8,10,(i&1)==j?ocean:slate,2);
            }
            rect(z+14,y+60,66,4,slate,2);
            rect(z+88,y+58,7,7,amber,3);
        }
    }
};
}
Text chart(const List& list,bool ru,bool phone){
    auto l=[=](View en,View local){return Text(ru?local:en);};
    auto num=[=](double n,int places=1){
        auto t=fixed(n,places);
        if(ru)std::replace(t.begin(),t.end(),'.',',');
        return t;
    };
    Ink c;
    const int w=phone?660:1280,margin=phone?28:44,head=phone?210:225;
    const int row=phone?347:242,h=head+row*int(list.size())+(phone?109:96);
    const auto title=l("Loading split weights","Загрузка весов на паре");
    const auto desc=l("Mean load time of the slower rank and total process reads on both hosts. Lower is better.",
                      "Среднее время загрузки на более медленной станции и общий объём чтения. Чем меньше, тем лучше.");
    c.s<<"<svg xmlns=\"http://www.w3.org/2000/svg\" role=\"img\" width=\""<<w<<"\" height=\""<<h
       <<"\" viewBox=\"0 0 "<<w<<" "<<h<<"\" font-family=\"Inter,Arial,sans-serif\">"
       <<"<title>"<<title<<"</title><desc>"<<desc<<"</desc>\n"
       <<"<defs><linearGradient id=\"bg\" x1=\"0\" y1=\"0\" x2=\"1\" y2=\"1\">"
         "<stop stop-color=\"#1A2041\"/><stop offset=\"1\" stop-color=\"#091926\"/></linearGradient>"
         "<linearGradient id=\"new\"><stop stop-color=\"#3BA6C8\"/><stop offset=\"1\" stop-color=\"#62F7CD\"/></linearGradient></defs>";
    c.rect(0,0,w,h,"url(#bg)",28);
    c.text(margin,49,21,"STRIX HALO    /    TP2    /    SSD",ocean,700);
    c.text(margin,phone?106:119,phone?42:60,title,paper,700);
    if(!phone)c.drive(w-289,48);
    int y=phone?159:177;
    c.rect(margin,y-17,16,16,amber,4);
    c.text(margin+28,y,phone?24:26,l("Whole blocks","Целые блоки"),paper,600);
    const int mid=phone?298:335;
    c.rect(mid,y-17,16,16,ocean,4);
    c.text(mid+28,y,phone?24:26,l("Local slices","Только своя часть"),paper,600);
    double max_time=0,max_reads=0;
    for(auto& m:list)for(bool b:{false,true}){
        max_time=std::max(max_time,m.seconds(b));max_reads=std::max(max_reads,m.gib(b));
    }
    y=head;
    for(auto& m:list){
        const int x=margin+24;
        c.rect(margin,y,w-2*margin,row-17,"#182842",18);
        c.text(x,y+47,phone?29:34,m.model,paper,700);
        const auto delta=num(std::abs(m.saved()),1)+"%";
        const bool better=m.saved()>=0;
        c.text(w-x,y+47,phone?28:32,(phone ? Text(better?"−":"+"):
              better ? l("Mean time saved  ","Средняя экономия  "):l("Longer by  ","Дольше на  "))+delta,
              better?ocean:amber,700,"end");
        auto bars=[&](int left,int top,Text heading,double a,double b,double cap,Text unit){
            auto s=[&](double v){return num(v,1)+" "+unit;};
            int span=phone?w-2*x-145:(w-2*x)/2-173;
            c.text(left,top,phone?23:24,heading,muted,600);
            for(int k=0;k<2;k++){
                const auto n=k?b:a;
                const int cy=top+20+k*39;
                c.rect(left,cy,span,18,slate,6);
                c.rect(left,cy,n/cap*span,18,k?"url(#new)":amber,6);
                c.text(left+span+18,cy+18,phone?24:26,s(n),k?ocean:paper,600);
            }
        };
        const auto count=std::to_string(m.runs.size());
        bars(x,y+96,l("Mean load · ","Загрузка · ")+count+l(" pairs"," пары"),m.seconds(false),m.seconds(true),max_time,l("s","с"));
        bars(phone?x:w/2+21,y+(phone?223:96),l("Both drives combined","С обоих дисков"),m.gib(false),m.gib(true),max_reads,l("GiB","ГиБ"));
        y+=row;
    }
    const auto first=l("All starts included, even regressions. ","Среднее по всем запускам. ");
    const auto last=l("Each run uses the slower station’s load time.","Время загрузки берём по последней станции.");
    if(phone){
        c.text(margin,y+30,22,first,muted);
        c.text(margin,y+67,22,last,muted);
    }else c.text(margin,y+42,24,first+last,muted);
    c.s<<"</svg>\n";
    return c.s.str();
}
} // namespace st::startup
