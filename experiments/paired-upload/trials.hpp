// SPDX-License-Identifier: MIT
#pragma once
#include "startup.hpp"

namespace st::upload {
struct Probe {
    Text model, graph;
    u64 width=0, matched=0, accepted=0, proposed=0, valid=0, lost=0, gained=0;
    double rate=0, first=0, wall=0;
};
inline std::vector<Probe> examine(const Json& trials){
    const Words names{"py_cache","en_sky","ts_queue","ru_rail","tool","schema","calc","caps","spot_04","spot_17","think_spot_01"};
    require(trials.is_array() && trials.size()>=4 && trials.size()<=64,"GLM probe groups");
    std::vector<Probe> result;
    std::map<Text,Json> control;
    std::map<Text,u64> drafts;
    std::set<Text> keys;
    std::map<Text,Json> fingerprints;
    for(const auto& item:trials){
        const auto weights=str(item.at("set")), graph=str(item.at("graph"));
        const auto& rows=item.at("rows");
        const auto width=count(item.at("draft"));
        require(item.size()==4 && one_of(weights,{"iq1-m","loop-iq2"}) &&
                one_of(graph,{"original","base","join","range"}) && width<=7 &&
                rows.is_array() && rows.size()==names.size(),"invalid GLM trial");
        require(keys.insert(weights+"-"+graph+"-"+std::to_string(width)).second,"duplicate GLM trial");
        if(graph=="original"){
            require(width==0 && !control.contains(weights),"invalid GLM reference");
            control.emplace(weights,rows);
        }
        require(control.contains(weights),"GLM reference missing");
        auto& m=result.emplace_back();
        m.model=weights=="iq1-m"?"IQ1M":"IQ2";
        m.graph=graph;
        m.width=width;
        std::vector<double> rates,first;
        for(size_t j=0;j<names.size();++j){
            const auto& r=rows.at(j);
            const auto& ref=control.at(weights).at(j);
            const auto id=str(r.at("answer_id"));
            const auto f=count(r.at("first_us")),l=count(r.at("last_us")),w=count(r.at("wall_us"));
            const auto a=count(r.at("accepted")),d=count(r.at("proposed")),n=count(r.at("tokens"));
            const auto ok=r.at("valid").get<bool>();
            require(r.is_object() && r.size()==9 && r.at("task")==names[j] && f>0 && f<=l &&
                    l<=w && w<600000000 && n>0 && n<=4096 && id.size()==64 &&
                    id.find_first_not_of("0123456789abcdef")==Text::npos,"bad GLM probe row");
            const Json mark{names[j],n,ok};
            auto [it,inserted]=fingerprints.emplace(id,mark);
            require(inserted||it->second==mark,"conflicting output fingerprint");
            require(a<=d && a<=n && d<=(n+1)*width,"invalid GLM draft counters");
            m.matched+=id==str(ref.at("answer_id"));
            m.wall+=static_cast<double>(w)/1e6;
            if(j<4){
                require(n==320 && f<l && ok && (!width||d>0),"bad GLM speed sample");
                rates.push_back(319e6/static_cast<double>(l-f));
                first.push_back(static_cast<double>(f)/1e6);
                m.accepted+=a;
                m.proposed+=d;
            }else{
                const bool before=ref.at("valid").get<bool>();
                m.valid+=ok;
                m.lost+=before&&!ok;
                m.gained+=!before&&ok;
            }
        }
        if(width)++drafts[weights];
        m.rate=median(rates);
        m.first=median(first);
    }
    require(control.size()==2 && drafts.size()==2,"missing GLM reference or draft");
    return result;
}
inline Text comparison(const std::vector<Probe>& rows,bool ru){
    std::ostringstream s;
    s<<(ru?"| Веса | Режим | Черновик | API, ток/с | Первый токен, с | 11 запросов, с | Принято | Верно | Потери / прибавка | Совпало |\n":
            "| Weights | Mode | Draft | API tok/s | First token, s | 11 requests, s | Accepted | Passed | Lost / gained | Identical |\n")
     <<"|:--|:--|--:|--:|--:|--:|--:|--:|--:|--:|\n";
    for(const auto& p:rows){
        s<<"| "<<p.model<<" | "<<p.graph<<" | "<<p.width<<" | "<<number(p.rate,2,ru)
         <<" | "<<number(p.first,2,ru)<<" | "<<number(p.wall,2,ru)<<" | ";
        if(p.proposed)s<<p.accepted<<"/"<<p.proposed;
        else s<<"—";
        s<<" | "<<p.valid<<"/7 | "<<p.lost<<" / "<<p.gained<<" | "<<p.matched<<"/11 |\n";
    }
    return s.str();
}

inline std::vector<Probe> route_pairs(const Json& trials,const Json& series,View model="IQ1M"){
    require(model=="IQ1M"||model=="IQ2","route model");
    const auto normal=examine(trials);
    size_t pos=0;
    while(pos<normal.size()&&!(normal[pos].model==model&&normal[pos].graph=="range"&&normal[pos].width==3))++pos;
    require(pos<normal.size()&&series.is_array()&&series.size()==4,"route comparison layout");
    const auto& base=trials.at(pos).at("rows");
    std::set<Text> seen;
    std::vector<Probe> measurements;
    for(size_t i=0;i<series.size();++i){
        const auto& item=series.at(i);
        const bool overlap=i==1||i==2;
        require(item.is_object()&&item.size()==2&&item.at("group").get<bool>()==overlap,"route comparison order");
        const auto& data=item.at("rows");
        require((i!=0||data==base)&&seen.insert(data.dump()).second,"route comparison reuse");
        // Apply the same range, request ID, grade and timing checks as the main study.
        auto rerun=trials;
        rerun.at(pos).at("rows")=data;
        const auto checked=examine(rerun);
        for(size_t j=0;j<base.size();++j){
            for(const auto key:{"task","valid","tokens","answer_id","accepted","proposed"}){
                require(base.at(j).at(key)==data.at(j).at(key),"route comparison differs");
            }
        }
        measurements.push_back(checked.at(pos));
    }
    return measurements;
}
inline Text route_table(const std::vector<Probe>& samples,bool ru){
    require(samples.size()==4,"route comparison length");
    std::ostringstream s;
    s<<(ru?"| № | Обработка | ток/с | Первый токен, с | 11 запросов, с | Верно |\n":
            "| Run | Mode | tok/s | First token, s | 11 requests, s | Passed |\n")
     <<"|--:|:--|--:|--:|--:|--:|\n";
    for(size_t i=0;i<4;++i){
        const auto& p=samples[i];
        const bool group=i==1||i==2;
        s<<"| "<<i+1<<" | "<<(group?(ru?"Совместно":"Grouped"):(ru?"Обычно":"Control"))
         <<" | "<<number(p.rate,3,ru)<<" | "<<number(p.first,3,ru)<<" | "<<number(p.wall,3,ru)<<" | "<<p.valid<<"/7 |\n";
    }
    const double control=samples[0].wall+samples[3].wall;
    const double grouped=samples[1].wall+samples[2].wall;
    const double change=100.0*(grouped/control-1);
    s<<"\n"<<(ru?"Суммарное время изменилось на ":"Total time changed by ")<<number(change,2,ru)
     <<(ru?"%. Все 11 ответов совпали во всех четырёх запусках. Две пары дают предварительную оценку.\n":
            "%. All 11 outputs matched across the four runs. Two pairs provide a preliminary estimate.\n");
    return s.str();
}
}
