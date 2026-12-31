// SPDX-License-Identifier: MIT
#pragma once
#include "common.hpp"
namespace st::allocations {
inline u64 target_size(const Json& manifest){
    const auto& files=manifest.at("model").at("files");
    require(files.is_array() && files.size()==19,"expected all GLM-5.4 model files");
    std::set<Text> seen;
    u64 sum=0;
    for(const auto& item:files){
        require(seen.insert(str(item.at("path"))).second,"same model file twice");
        sum=add(sum,count(item.at("size")));
    }
    return sum;
}
inline Text table(const Json& samples,const Json& api,const fs::path& dir,bool ru){
    auto l=[=](View a,View b){return Text(ru?b:a);};
    constexpr u64 gib=u64{1}<<30;
    auto fmt=[=](double x,int p=2){
        auto v=fixed(x,p);
        if(ru)std::replace(v.begin(),v.end(),'.',',');
        return v;
    };
    require(samples.is_array() && !samples.empty() && samples.size()<=3,
            "invalid GLM-5.4 memory observations");
    const auto compact=target_size(json(dir/"weights.json"));
    const auto aware=target_size(json(dir/"loop-iq2.json"));
    const auto draft=count(json(dir/"dflash2.json").at("files").at(0).at("size"));
    require(compact==174497593344ULL && aware==214613096448ULL && draft==1132707904ULL,
            "GLM-5.4 checkpoint changed");
    std::ostringstream s;
    s<<l("| Run | Model | Window | Files on A, GiB | GPU 0 / 1, GiB | Available A / B, GiB | Ready, s | Host swap out A / B, pages |",
         "| Серия | Модель | Окно | Файлы на A, ГиБ | GPU 0 / 1, ГиБ | Доступно A / B, ГиБ | Старт, с | Подкачка A / B, страниц |")
     <<"\n|:--|:--|--:|--:|--:|--:|--:|--:|\n";
    std::set<Text> keys;
    for(const auto& v:samples){
        const auto id=str(v.at("set")),study=str(v.at("suite"));
        const auto& ranks=v.at("ranks");
        const auto& ready=v.at("ready_ms");
        require(v.size()==6 && one_of(id,{"iq1-m","loop-iq2"}) &&
                one_of(study,{"api","loopmini"}) && count(ready)>0 && count(ready)<3600000 &&
                ranks.is_array() && ranks.size()==2,"unknown hardware run");
        const auto width=count(v.at("draft")),window=count(v.at("context"));
        if(study=="api"){
            require(id==str(api.at("settings").at("set")) && width==count(api.at("settings").at("draft")) &&
                    window==count(api.at("context")) && keys.insert("api").second,
                    "memory snapshot does not match the deployed API");
        }else{
            require(window==32768 && !width && keys.insert(id).second,"expected the initial 32K runs");
        }
        auto both=[&](View field){
            return fmt(count(ranks.at(0).at(field))/double(gib))+" / "+
                   fmt(count(ranks.at(1).at(field))/double(gib));
        };
        for(const auto& r:ranks){
            auto g=count(r.at("gtt_ready")),last=count(r.at("gtt_last"));
            auto ram=count(r.at("min_ram")),free=count(r.at("min_gtt_free"));
            const auto out=count(r.at("swap_out_pages"));
            const bool tracked=r.contains("startup_service_peak");
            const bool idle=tracked ? (r.size()==7 && !count(r.at("startup_service_peak")) &&
                    !count(r.at("during_requests_pages")) && out<(1u<<25)) : (r.size()==5 && !out);
            require(idle && g>40*gib && last>40*gib && free>=3*gib &&
                    ram>=3*gib && ram<=128*gib && add(std::max(g,last),free)<=128*gib,"unexpected memory counters");
        }
        s<<"| "<<(study=="api"?"API":"loopmini")<<" | "<<(id=="iq1-m"?"Compact IQ1M":"LoopAware IQ2")
         <<" | "<<window<<" | "<<fmt(((id=="iq1-m"?compact:aware)+(width?draft:0))/double(gib))
         <<" | "<<both("gtt_ready")<<" | "<<both("min_ram")<<" | "<<fmt(count(ready)/1000.,1)<<" | "
         <<count(ranks[0].at("swap_out_pages"))<<" / "<<count(ranks[1].at("swap_out_pages"))<<" |\n";
    }
    require(keys.contains("api"),"API run missing");
    return s.str();
}
} // namespace st::allocations
