// SPDX-License-Identifier: MIT
#pragma once
#include "mix_graph.hpp"

namespace st::mixed {
inline Text details(const Result& v,bool ru){
    const auto& r=v.launches;
    require(r.pairs.size()==6 && r.primary.n==56,"expected six paired starts");
    const auto l=[=](View a,View b){return Text(ru?b:a);};
    const auto num=[ru](double x){
        auto t=fixed(x,2);
        if(ru)std::replace(t.begin(),t.end(),'.',',');
        return t;
    };
    const auto range=[&](double x,double y){return num(x)+" → "+num(y);};
    const auto interval=[&](double x,double y){return num(x)+"% … "+num(y)+"%";};
    const auto bounds=sensitivity(r);
    const auto& a=r.base;
    const auto& b=r.trial;
    const auto unit=l(" s"," с");
    const auto gb=l(" GB"," ГБ");
    const auto count=std::to_string(r.all.n);
    const auto ok=std::to_string(r.all.ok);
    std::ostringstream s;
    s<<l("**API ready** in ","**Готовность API** в среднем через ")
     <<range(a.ready,b.ready)<<unit<<l(" on average. ",". ")
     <<l("Mean time to load weights ","Среднее время загрузки весов ")<<range(a.load,b.load)<<unit
     <<l(". Data read by both processes ",". Суммарное чтение с дисков ")<<range(a.read(),b.read())<<gb<<".\n\n"
     <<l("B was ready first in ","Вариант B был готов раньше в ")<<r.faster<<l(" of 6 pairs. "," из 6 пар. ")
     <<l("Time saved ","Сокращение времени запуска ")<<num(100*(1-b.ready/a.ready))<<"%. "
     <<l("The middle 95% of paired resamples by launch order span ",
          "Центральные 95% повторных выборок с сохранением порядка запусков дают ")
     <<interval(bounds.low,bounds.high)<<l(". Omitting one pair at a time gives ",". Если исключать по одной паре, получаем ")
     <<interval(bounds.omit_low,bounds.omit_high)<<".\n\n"
     <<(v.method=="exchange"?
        l("At each start, each host sent ","При каждом запуске каждая станция отправила "):
        l("Each start transferred ","При каждом запуске передано "))<<r.bytes
     <<l(" bytes in "," байт. Число сообщений — ")<<r.messages<<l(" messages. ",". ")
     <<l("Both ranks checked the payload against their own files in a separate run. ",
          "В отдельном запуске обе станции сверили переданные байты со своими файлами. ")
     <<l("Identical answers ","Совпало ответов ")<<count<<"/"<<count
     <<l(". Passed ",". Прошло проверки ")<<ok<<"/"<<count<<". "
     <<l("The 56 shared requests after warmup took ","После прогрева 56 основных запросов заняли ")
     <<range(r.primary.base.seconds,r.primary.patch.seconds)<<unit
     <<l(". Decode rate ",". Скорость генерации ")<<range(r.primary.base.rate(),r.primary.patch.rate())
     <<l(" tok/s."," ток/с.")<<"\n\n"
     <<l("| Order | Set | API ready, s | Load, s | Read, GB | Matched | Passed |\n",
          "| Порядок | Набор | До готовности, с | Загрузка, с | Чтение, ГБ | Совпало | Верно |\n")
     <<"|:--|--:|--:|--:|--:|--:|--:|";
    for(const auto& item:r.pairs){
        const auto& first=item.before;
        const auto& second=item.after;
        s<<"\n| "<<item.order<<" | "<<item.seed<<" | "<<range(first.ready,second.ready)
         <<" | "<<range(first.load,second.load)<<" | "<<range(first.read(),second.read())
         <<" | "<<item.requests<<" | "<<item.correct<<" |";
    }
    return s.str();
}
inline Text tables(const std::vector<Result>& runs,bool ru){
    std::ostringstream s;
    for(const auto& r:runs){
        if(r.alias=="qwen-fast-pair")continue;
        if(s.tellp()>0)s<<"\n\n";
        s<<"## "<<r.model<<"\n\n"<<details(r,ru);
    }
    require(s.tellp()>0,"no additional profiles");
    return s.str();
}
} // namespace st::mixed
