// SPDX-License-Identifier: MIT
#include "prompt_partition.hpp"
#include <sstream>

namespace st::partition {
Text chart(const Trial& t,bool ru,bool phone) {
    auto tr=[ru](View en,View local){return Text(ru?local:en);};
    auto number=[ru](double x){
        auto v=fixed(x,2);
        if(ru)std::replace(v.begin(),v.end(),'.',',');
        return v;
    };
    auto change=[&](double x){return (x>0?"+":"")+number(x)+"%";};
    const int w=phone?600:1216, h=phone?856:518, pad=phone?28:40;
    constexpr View mint="#54e2ce",violet="#bdacff",ice="#f3f6ff",sky="#b6c4df",sub="#2d3956";
    std::ostringstream s;
    auto txt=[&](double x,double y,int size,View value,View fill,int weight=600,View anchor="start"){
        s<<"<text x=\""<<x<<"\" y=\""<<y<<"\" fill=\""<<fill<<"\" text-anchor=\""<<anchor
         <<"\" font-size=\""<<size<<"\" font-weight=\""<<weight<<"\">"<<escape_xml(value)<<"</text>\n";
    };
    auto rect=[&](double x,double y,double width,double height,int r,View fill){
        s<<"<rect x=\""<<x<<"\" y=\""<<y<<"\" width=\""<<width<<"\" height=\""<<height
         <<"\" rx=\""<<r<<"\" fill=\""<<fill<<"\"/>\n";
    };
    const auto title=tr("GLM-5.3 Flash · prompt processing","GLM-5.3 Flash · обработка запроса");
    s<<"<svg xmlns=\"http://www.w3.org/2000/svg\" role=\"img\" width=\""<<w<<"\" height=\""<<h
     <<"\" viewBox=\"0 0 "<<w<<" "<<h<<"\" aria-labelledby=\"head desc\"><title id=\"head\">"
     <<title<<"</title><desc id=\"desc\">"
     <<tr("Total elapsed seconds per group, before and after splitting remaining rows between GPUs.",
           "Сумма секунд по группам до и после разделения последних строк между GPU.")
     <<"</desc>\n";
    rect(0,0,w,h,24,"#101426");
    s<<"<g font-family=\"Inter,Arial,Helvetica,sans-serif\">\n";
    txt(pad,55,phone?33:39,phone?"GLM-5.3 Flash":title,ice,700);
    if(phone)txt(w-pad,52,22,tr("Input time","Время ввода"),mint,650,"end");
    txt(pad,phone?95:94,phone?23:24,tr("56 requests  ·  Two hosts  ·  Seconds","56 запросов  ·  Два узла  ·  Секунды"),sky);
    auto draw=[&](int x,int y,int span,View name,const Sample& group,double Timers::*field){
        double a=group.base.*field,b=group.patch.*field;
        const double high=std::max(a,b);
        require(high>0 && a>0 && b>0,"invalid elapsed time");
        const auto delta=100*(b/a-1);
        txt(x,y,phone?26:24,name,ice,700);
        txt(x+span,y,phone?29:26,change(delta),b<a?mint:"#ffa075",700,"end");
        const int room=span-(phone?218:214);
        auto bar=[&](int cy,double v,View label,View color){
            txt(x,cy,phone?23:20,label,color);
            rect(x+98,cy-16,room,15,7,sub);
            rect(x+98,cy-16,room*v/high,15,7,color);
            txt(x+span,cy,phone?25:22,number(v),color,650,"end");
        };
        bar(y+46,a,tr("Before","До"),sky);
        bar(y+83,b,tr("After","После"),mint);
    };
    const int span=phone?w-2*pad:(w-3*pad)/2;
    draw(pad,154,span,tr("Prefill","Обработка ввода"),t.at("main"),&Timers::prompt);
    draw(phone?pad:pad*2+span,phone?310:154,span,tr("To first event","До первого события"),t.at("main"),&Timers::first);
    draw(pad,phone?466:306,span,tr("End to end","Полный ответ"),t.at("main"),&Timers::full);
    draw(phone?pad:pad*2+span,phone?622:306,span,tr("Prefill on split requests","Ввод с разделением"),t.at("split"),&Timers::prompt);
    const auto& c=t.at("split");
    rect(pad,h-(phone?110:86),w-2*pad,phone?90:60,16,"#20213f");
    const auto x=std::to_string(c.wins)+"/"+std::to_string(c.n);
    txt(pad+19,h-(phone?74:48),phone?22:21,tr("Faster prefill on split requests","Ввод быстрее при разделении")+"   "+x,violet,650);
    txt(phone?pad+19:w-pad-18,h-(phone?41:48),phone?21:20,tr("Each bar pair has its own scale","У каждой пары своя шкала"),sky,500,phone?"start":"end");
    return s.str()+"</g>\n</svg>\n";
}
} // namespace st::partition
