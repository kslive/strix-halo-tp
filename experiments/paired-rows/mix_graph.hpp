// SPDX-License-Identifier: MIT
#pragma once
#include "mixed_evidence.hpp"

namespace st::mixed {
inline std::vector<Result> studies(){
    const auto folder=root()/"experiments/paired-rows";
    std::vector<Result> out(1);
    auto& q=out.front();
    q.model="Qwen3.8 Flash Next Q2";
    q.alias="qwen-fast-pair";
    q.method="both";
    q.prior="raw";
    q.launches=relay::verify_qwen(json(folder/"starts.json"));
    for(auto [key,alias]:std::array<std::pair<Text,Text>,3>{
        {{"flash-q4","qwen-quality-pair"},{"a3b","qwen4-gufo-pair"},{"uncensored","qwen4-uncensored-pair"}}}){
        const auto evidence=folder/(key+".json");
        if(!fs::exists(evidence))continue;
        out.push_back(verify(json(evidence),json(folder/(key+"-sizes.json")),alias));
    }
    return out;
}
inline Text graph(const std::vector<Result>& runs,bool ru,bool phone){
    require(!runs.empty() && runs.size()<=4,"expected one to four launch profiles");
    const auto lang=[ru](View en,View local){return Text(ru?local:en);};
    const auto print=[ru](double x,int n=2){
        Text t=fixed(x,n);
        if(ru)std::replace(t.begin(),t.end(),'.',',');
        return t;
    };
    constexpr View title="#F1F6FF",soft="#B9C9E6",a="#90A4C8",b="#62E6CD",muted="#2A3A55";
    const int w=phone?660:1280,left=phone?28:44,right=w-left;
    const int step=phone?282:195,top=phone?198:162;
    const int footer=top+step*int(runs.size()),h=footer+(phone?104:80);
    const auto name=lang("Qwen · time to a ready API","Qwen · время до готовности API");
    const auto subtitle=lang("Mean seconds per start on two stations","Среднее время запуска на двух станциях");
    std::ostringstream s;
    s<<"<svg xmlns=\"http://www.w3.org/2000/svg\" role=\"img\" width=\""<<w<<"\" height=\""<<h
     <<"\" viewBox=\"0 0 "<<w<<" "<<h<<"\" font-family=\"Inter,Arial,sans-serif\">"
     <<"<title>"<<name<<"</title><desc>"<<subtitle<<"</desc>\n"
       "<defs><linearGradient id=\"sky\" x1=\"0\" y1=\"0\" x2=\"1\" y2=\"1\">"
       "<stop stop-color=\"#1A2544\"/><stop offset=\"1\" stop-color=\"#0A1528\"/></linearGradient>"
       "<linearGradient id=\"accent\"><stop stop-color=\"#47BBDC\"/><stop offset=\"1\" stop-color=\"#62E6CD\"/>"
       "</linearGradient></defs>\n";
    auto txt=[&](int x,int y,int size,View text,View color,int weight,bool end=false){
        s<<"<text x=\""<<x<<"\" y=\""<<y<<"\" font-size=\""<<size<<"\" fill=\""<<color
         <<"\" font-weight=\""<<weight<<"\" text-anchor=\""<<(end?"end":"start")<<"\">"<<text<<"</text>\n";
    };
    auto rect=[&](double x,double y,double width,int height,int r,View fill){
        s<<"<rect x=\""<<x<<"\" y=\""<<y<<"\" width=\""<<width<<"\" height=\""<<height
         <<"\" rx=\""<<r<<"\" fill=\""<<fill<<"\"/>\n";
    };
    rect(0,0,w,h,26,"url(#sky)");
    txt(left,phone?55:59,phone?34:41,name,title,740);
    txt(left,phone?99:102,phone?24:25,subtitle,soft,520);
    auto key=[&](int x,View fill,View text){
        const auto y=phone?154:103;
        rect(x,y-17,19,19,5,fill);
        txt(x+30,y,phone?23:24,text,title,600);
    };
    key(phone?left:664,a,lang("Separate reads","Без обмена"));
    key(phone?280:931,b,lang("Shared reads","С обменом"));
    double maximum=1;
    for(const auto& item:runs)maximum=std::max({maximum,item.launches.base.ready,item.launches.trial.ready});
    maximum=std::ceil(maximum/5.)*5.;
    const int end=phone?right:right-314;
    for(size_t i=0;i<runs.size();++i){
        const auto& item=runs[i];
        const auto& r=item.launches;
        int y=top+int(i)*step;
        rect(left,y-5,w-2*left,1,0,"#354763");
        const Text gain="−"+print(100*(1.-r.trial.ready/r.base.ready),1)+"%";
        const auto reading=print(r.base.read(),1)+" → "+print(r.trial.read(),1)+lang(" GB"," ГБ");
        const auto seconds=print(r.base.ready)+" → "+print(r.trial.ready)+lang(" s"," с");
        const auto wins=std::to_string(r.faster)+"/"+std::to_string(r.pairs.size());
        require(r.trial.ready<r.base.ready && r.trial.read()<r.base.read(),"show validated gains only");
        txt(left,y+40,phone?28:30,item.model,title,720);
        txt(right,y+40,phone?29:32,gain,b,740,true);
        const int bars=y+(phone?120:67);
        const int unit=phone?32:30;
        const double length=end-left;
        for(int j:{0,1}){
            const auto time=j?r.trial.ready:r.base.ready;
            rect(left,bars+unit*j,length,19,9,muted);
            rect(left,bars+unit*j,length*time/maximum,19,9,j?"url(#accent)":a);
        }
        if(phone){
            txt(left,y+91,34,seconds,title,710);
            txt(left,y+215,23,lang("Disk reads","Чтение с дисков"),soft,540);
            txt(right,y+215,24,reading,title,650,true);
            txt(left,y+255,22,lang("Faster starts","Запусков с выигрышем"),soft,540);
            txt(right,y+255,23,wins,b,660,true);
        }else{
            txt(right,y+108,29,seconds,title,700,true);
            txt(left,y+162,23,lang("Disk reads   ","Чтение с дисков   ")+reading,soft,560);
            txt(right,y+162,23,lang("Faster starts   ","Запусков с выигрышем   ")+wins,soft,560,true);
        }
    }
    rect(left,footer-5,w-2*left,1,0,"#354763");
    const auto note1=lang("Each start uses new processes.","Каждый запуск в новых процессах.");
    const auto note2=lang("All bars use the same scale.","У всех полос одна шкала.");
    if(phone){
        txt(left,footer+36,22,note1,soft,500);
        txt(left,footer+73,22,note2,soft,500);
    }else txt(left,footer+44,22,note1+"   "+note2,soft,500);
    s<<"</svg>\n";
    return s.str();
}
} // namespace st::mixed
