// SPDX-License-Identifier: MIT
#pragma once
#include "pages.hpp"

namespace st::pages {
// The loader reports device-wide HIP use at load completion. Keep those
// readings distinct from file sizes and the operating system's GTT counters.
inline Text memory_table(const Json& log,const Json& files,const Json& replay,bool ru){
    const auto& shards=files.at("model").at("files");
    const auto& tensors=log.at("gguf_tensor_counts");
    const auto& table=log.at("engram");
    require(shards.size()==7 && tensors.size()==7 && count(table.at("shard"))==7 &&
            count(tensors.at(6))==1 && table.at("tensor")=="per_layer_token_embd.weight" &&
            table.at("type")=="Q5_K","unexpected Engram layout");
    const auto& dims=table.at("dimensions");
    require(dims.size()==2 && count(dims.at(0))==256,"expected a Q5_K block per row");
    // GGUF v3 in this release has a 192-byte header in the Engram shard.
    auto engram=add(192,mul(176,count(dims.at(1))));
    require(count(shards.at(6).at("size"))==engram,"Engram file size mismatch");
    u64 disk=0;
    for(auto key:{"model","draft","projection"})
        for(const auto& item:files.at(key).at("files")) disk=add(disk,count(item.at("size")));
    require(log.at("profile")=="deepseek41-q2-pair" && log.at("profile")==replay.at("alias") &&
            log.at("event")=="load_completed" && count(log.at("sessions"))==1 &&
            count(log.at("context_tokens"))==1048576 && log.at("rank_order")==Json::array({0,1}) &&
            count(replay.at("allocated_gib"))==1,"wrong load configuration");
    const auto& runs=replay.at("runs");
    const auto& loads=log.at("launches");
    const auto& total=log.at("gpu_device_total_mib");
    require(runs.size()==2 && loads.size()==4 && total.is_array() && total.size()==2,
            "expected AB and BA on two ranks");
    for(size_t i=0;i<4;i++){
        const auto& row=loads.at(i);
        const auto& run=runs.at(i/2);
        require(row.at("order")==run.at("order") && row.at("order")== (i<2?"AB":"BA") &&
                count(row.at("seed"))==count(run.at("seed")) &&
                count(row.at("branch_cache_gib"))==u64(i==1||i==2),"wrong replay order");
        const auto& used=row.at("gpu_device_used_mib");
        require(used.is_array() && used.size()==2,"missing device reading");
        for(size_t r:{0,1})
            require(count(used.at(r))>0 && count(used.at(r))<=count(total.at(r)),
                    "device reading outside capacity");
    }
    auto mib=[&](u64 n){return fmt(double(n)/1024,ru);};
    auto gib=[&](u64 n){return fmt(double(n)/(1024*1024*1024),ru);};
    auto measured=[&](size_t i,size_t r){
        auto a=count(loads.at(i).at("gpu_device_used_mib").at(r));
        auto b=count(loads.at(3-i).at("gpu_device_used_mib").at(r));
        return a==b?mib(a):mib(std::min(a,b))+"–"+mib(std::max(a,b));
    };
    std::ostringstream s;
    s<<tr(ru,"Each SSD has **","На каждом SSD лежит **")<<gib(disk)
     <<tr(ru," GiB** for the [seven model files, draft and optional projector]",
             " ГиБ**. Это [семь файлов модели, черновик и проектор для изображений]")
     <<"(models/deepseek-v41-flash/weights.json). "
     <<tr(ru,"The last shard holds the **","Седьмой файл занимает **")
     <<gib(engram)<<tr(ru," GiB** Engram table. Gufo reads rows on demand.",
             " ГиБ**. Он содержит таблицу Engram, из которой Gufo читает строки по запросу.")<<"\n\n"
     <<tr(ru,"| GPU · GiB | HIP capacity | Branch cache off | 1 GiB limit |",
             "| GPU · ГиБ | Доступно HIP | Без кэша веток | Лимит 1 ГиБ |")
     <<"\n| :-- | --: | --: | --: |\n";
    for(size_t r:{0,1}){
        if(r)s<<"\n";
        s<<"| "<<(r?"B":"A")<<" · rank "<<r<<" | "<<mib(count(total.at(r)))<<" | "
         <<measured(0,r)<<" | **"<<measured(1,r)<<"** |";
    }
    return s.str();
}
inline Text memory_table(bool ru){
    auto dir=root()/"models/deepseek-v41-flash";
    return memory_table(json(dir/"memory.json"),json(dir/"weights.json"),
                        json(root()/"experiments/dialogue/switches/deepseek.json"),ru);
}
} // namespace st::pages
