// SPDX-License-Identifier: MIT
#include "schedule.hpp"

namespace st::schedule {
Text chart(const std::vector<Comparison>& tests, bool ru, bool phone) {
    require(!tests.empty(), "missing data for block scheduling chart");
    auto tr=[ru](View en,View local){return Text(ru?local:en);};
    auto fmt=[ru](double x,int digits=2){
        auto s=fixed(x,digits);
        if(ru)std::replace(s.begin(),s.end(),'.',',');
        return s;
    };
    auto gain=[&](double x){return (x>0?"+":"")+fmt(x)+"%";};
    const int w=phone?480:1100;
    const int top=phone?96:110;
    const int row=phone?400:274;
    const int h=top+int(tests.size())*row+(phone?66:68);
    const int pad=phone?22:38;
    constexpr View mint="#54e3cf",white="#f5f7ff",sky="#b3c1dc",violet="#bdadff";
    std::ostringstream s;
    auto text=[&](double x,int y,int px,int wt,View color,View t,View anchor="start"){
        s<<"<text x=\""<<x<<"\" y=\""<<y<<"\" fill=\""<<color<<"\" font-size=\""<<px
         <<"\" font-weight=\""<<wt<<"\" text-anchor=\""<<anchor<<"\">"<<t<<"</text>\n";
    };
    auto rect=[&](int x,int y,int width,int height,int r,View color){
        s<<"<rect x=\""<<x<<"\" y=\""<<y<<"\" width=\""<<width<<"\" height=\""<<height
         <<"\" rx=\""<<r<<"\" fill=\""<<color<<"\"/>\n";
    };
    auto line=[&](int x,int y,int end,int end_y,int px,View color){
        s<<"<path d=\"M"<<x<<" "<<y<<" L"<<end<<" "<<end_y<<"\" fill=\"none\" stroke=\""
         <<color<<"\" stroke-width=\""<<px<<"\" stroke-linecap=\"round\"/>\n";
    };
    Text title=tr("Decode gain by run order","Прирост генерации по порядку запуска");
    if(phone)title=tr("Decode gain","Прирост генерации");
    s<<"<svg xmlns=\"http://www.w3.org/2000/svg\" width=\""<<w<<"\" height=\""<<h<<"\" viewBox=\"0 0 "
     <<w<<" "<<h<<"\" role=\"img\" font-family=\"Arial,Helvetica,sans-serif\">"
     <<"<title>"<<title<<"</title>\n";
    rect(0,0,w,h,22,"#101426");
    text(pad,phone?38:48,phone?26:34,700,white,title);
    text(w-pad,phone?36:46,phone?18:22,700,mint,tr("2 GPUs","2 GPU"),"end");
    text(pad,phone?68:81,phone?17:21,400,sky,
         phone?tr("28 tasks × 2 orders  ·  Identical outputs","28 задач × 2 порядка  ·  Ответы совпали"):
               tr("28 tasks in each direction  ·  Identical outputs  ·  Model-side timing",
                  "28 задач в каждом порядке  ·  Ответы совпали  ·  Время по счётчику движка"));
    int y=top;
    for (auto& trial:tests) {
        const auto& study=trial.primary;
        const auto& p=study.at("all");
        const auto stat=paired(study);
        const auto& ab=study.at("AB");
        const auto& ba=study.at("BA");
        const double a=100*(ab.patch.rate()/ab.base.rate()-1);
        const double b=100*(ba.patch.rate()/ba.base.rate()-1);
        const double hi=std::max({stat.rate.high,stat.decode,a,b,0.0});
        const double lo=std::min({stat.rate.low,stat.decode,a,b,0.0});
        double right=std::max(1.0,std::ceil(hi*1.07)),left=std::floor(lo);
        int x0=phone?pad+14:511, x1=w-pad-19;
        auto pos=[&](double d){
            return int(std::lround(x0+(d-left)/(right-left)*(x1-x0)));
        };
        rect(phone?10:17,y-5,w-(phone?20:34),row-15,17,"#1b2138");
        text(pad+5,y+32,phone?21:25,700,white,study.model);
        text(w-pad-5,y+32,phone?21:25,700,mint,gain(stat.decode),"end");
        const auto speeds=fmt(p.base.rate())+" → "+fmt(p.patch.rate());
        text(pad+5,y+(phone?75:90),phone?30:37,700,mint,speeds);
        text(pad+5,y+(phone?102:123),phone?17:19,400,sky,
             tr("tok/s  ·  56 paired responses","ток/с  ·  56 пар ответов"));
        const int base=phone?y+145:y+165;
        auto order=[&](int yy,View name,const drafts::Pair& part,double change){
            text(pad+5,yy,phone?18:20,700,sky,name);
            text(phone?144:175,yy,phone?18:20,600,white,fmt(part.base.rate())+" → "+fmt(part.patch.rate()));
            text(phone?w-pad-6:420,yy,phone?18:20,700,violet,gain(change),"end");
        };
        order(base,tr("A first","Сначала A"),ab,a);
        order(base+(phone?34:39),tr("B first","Сначала B"),ba,b);
        const int axis=y+(phone?287:136);
        const int low=pos(stat.rate.low),high=pos(stat.rate.high),middle=pos(stat.decode);
        text(x0,axis-53,phone?17:20,600,sky,tr("95% interval","Интервал 95%"));
        text(x1,axis-53,phone?17:20,700,mint,fmt(stat.rate.low)+"% … "+fmt(stat.rate.high)+"%","end");
        line(x0,axis,x1,axis,3,"#475675");
        for (auto tick : {left,(left+right)*.5,right}) {
            int x=pos(tick);
            line(x,axis-14,x,axis+14,2,"#7181a6");
            text(x,axis+43,phone?16:18,500,sky,fmt(tick,std::floor(tick)==tick?0:1)+"%","middle");
        }
        line(low,axis,high,axis,6,mint);
        line(low,axis-10,low,axis+10,3,mint);
        line(high,axis-10,high,axis+10,3,mint);
        s<<"<circle cx=\""<<middle<<"\" cy=\""<<axis<<"\" r=\"10\" fill=\""<<white
         <<"\" stroke=\"#1b2138\" stroke-width=\"3\"/>\n";
        text((x0+x1)/2,axis+(phone?73:81),phone?16:18,500,sky,
             tr("10,000 resamples by task","10 000 повторных выборок по задачам"),"middle");
        y+=row;
    }
    text(pad,y+(phone?15:32),phone?16:19,500,sky,
         phone?tr("A = Previous profile   ·   B = New schedule","A = Прошлый профиль   ·   B = Новый порядок"):
         tr("A = Previous profile  ·  B = New schedule  ·  The white marker shows the pooled gain.",
            "A = Прошлый профиль  ·  B = Новый порядок  ·  Белая точка показывает общий прирост."));
    if(phone)text(pad,y+42,16,500,sky,tr("The white marker shows the pooled gain.","Белая точка показывает общий прирост."));
    s<<"</svg>\n";
    return s.str();
}
} // namespace st::schedule
