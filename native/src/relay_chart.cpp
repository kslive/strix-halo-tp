// SPDX-License-Identifier: MIT
#include "transfer_load.hpp"

namespace st::relay {
namespace {
constexpr View ink="#F2F6FC",soft="#B3C5E0",old="#91A4CA",now="#5CE6CE",warn="#FFAD83";
struct Canvas {
    std::ostringstream s;
    void label(int x,int y,int size,View text,View color=ink,int weight=550,View align="start"){
        s<<"<text x=\""<<x<<"\" y=\""<<y<<"\" fill=\""<<color<<"\" font-size=\""<<size
         <<"\" font-weight=\""<<weight<<"\" text-anchor=\""<<align<<"\">"<<text<<"</text>\n";
    }
    void rect(double x,double y,double w,double h,View color,double r=0){
        s<<"<rect x=\""<<x<<"\" y=\""<<y<<"\" width=\""<<w<<"\" height=\""<<h
         <<"\" rx=\""<<r<<"\" fill=\""<<color<<"\"/>\n";
    }
};
}
Text chart(const Report& r,bool ru,bool phone){
    auto l=[=](View a,View b){return Text(ru?b:a);};
    auto num=[=](double n,int precision=1){
        auto t=fixed(n,precision);
        if(ru)std::replace(t.begin(),t.end(),'.',',');
        return t;
    };
    const int w=phone?660:1280,margin=phone?28:46;
    const int y0=phone?309:251,row=phone?113:87;
    const int foot=y0+int(r.pairs.size())*row,h=foot+(phone?102:88);
    auto heading=r.qwen?l("Qwen3.8 Flash Q2 · time to ready","Qwen3.8 Flash Q2 · время запуска"):
        r.striped?l("GLM-5.3 Flash · time to ready","GLM-5.3 Flash · время запуска"):
        l("DeepSeek V4.1 Flash · time to ready","DeepSeek V4.1 Flash · время запуска");
    auto desc=l("Seconds to a ready API for each launch pair. The two SSDs have different read speeds.",
                "Время до готовности API в секундах. Станции различаются скоростью чтения с SSD.");
    Canvas c;
    c.s<<"<svg xmlns=\"http://www.w3.org/2000/svg\" role=\"img\" width=\""<<w<<"\" height=\""<<h
       <<"\" viewBox=\"0 0 "<<w<<" "<<h<<"\" font-family=\"Inter,Arial,sans-serif\">"
       <<"<title>"<<heading<<"</title><desc>"<<desc<<"</desc>\n"
         "<defs><linearGradient id=\"shade\" x1=\"0\" y1=\"0\" x2=\"1\" y2=\"1\">"
         "<stop stop-color=\"#1A2442\"/><stop offset=\"1\" stop-color=\"#0A1528\"/></linearGradient>"
         "<linearGradient id=\"run\"><stop stop-color=\"#41B6D7\"/><stop offset=\"1\" stop-color=\"#60EBD1\"/>"
         "</linearGradient></defs>\n";
    c.rect(0,0,w,h,"url(#shade)",28);
    c.label(margin,phone?49:57,phone?30:37,heading,ink,740);
    const auto unit=l(" s"," с");
    c.label(margin,phone?92:101,phone?22:24,l("API ready · mean across launch pairs","Готовность API · среднее по парам"),soft);
    const double change=100*(r.trial.ready/r.base.ready-1);
    c.label(margin,phone?156:173,phone?((r.striped || r.qwen)?46:50):60,num(r.base.ready,(r.striped || r.qwen)?2:1)+" → "+num(r.trial.ready,(r.striped || r.qwen)?2:1)+unit,ink,750);
    c.label(w-margin,phone?156:173,phone?45:62,Text(change<0?"−":"+")+num(std::abs(change))+"%",
            change<0?now:warn,760,"end");
    auto key=[&](int x,int y,View color,View note){
        c.rect(x,y-15,17,17,color,5);
        c.label(x+29,y,phone?22:23,note,ink);
    };
    key(margin,phone?215:221,old,l("A   Local SSDs","A   Свои SSD"));
    key(phone?282:363,phone?215:221,now,l("B   Shared reads","B   Часть через сеть"));
    const auto order=l("Launch order","Порядок старта");
    const auto values=l("A  →  B, seconds","A  →  B, секунды");
    if(phone){
        c.label(margin,274,21,order,soft);
        c.label(w-margin,274,21,values,soft,550,"end");
    }else c.label(w-margin,221,22,values,soft,550,"end");
    double high=1;
    for(const auto& item:r.pairs)high=std::max({high,item.before.ready,item.after.ready});
    high=std::ceil(high/5)*5;
    for(size_t i=0;i<r.pairs.size();++i){
        const auto& item=r.pairs[i];
        const int y=y0+int(i)*row;
        bool faster=item.after.ready<item.before.ready;
        c.rect(margin,y-10,w-2*margin,1,"#304060");
        auto name=std::to_string(i+1)+"    "+(item.order=="AB"?"A › B":"B › A");
        c.label(margin,y+(phone?22:37),phone?25:26,name,soft,670);
        c.label(w-margin,y+(phone?22:37),phone?26:27,num(item.before.ready)+" → "+num(item.after.ready),
                faster?ink:warn,660,"end");
        const int x=phone?margin:217,bars=phone?y+42:y+11;
        const double width=phone?w-2*margin:w-2*margin-398;
        for(int k=0;k<2;++k){
            const auto time=k?item.after.ready:item.before.ready;
            c.rect(x,bars+24*k,width,15,"#263854",7);
            c.rect(x,bars+24*k,width*time/high,15,k?"url(#run)":old,7);
        }
    }
    auto count=std::to_string(r.faster)+"/"+std::to_string(r.pairs.size());
    auto bytes=(r.striped || r.qwen)?num(r.base.read(),1)+" → "+num(r.trial.read(),1)+l(" GB read"," ГБ чтения"):num(r.bytes/1e9,2)+l(" GB over the link"," ГБ по сети");
    c.label(margin,foot+21,phone?((r.striped || r.qwen)?21:23):24,bytes+"   ·   "+count+l(" faster starts"," запусков быстрее"),now,650);
    c.label(margin,foot+59,phone?21:22,l("New processes each time. Shorter is faster.","Новые процессы. Короче полоса — быстрее."),soft);
    c.s<<"</svg>\n";
    return c.s.str();
}
} // namespace st::relay
