// SPDX-License-Identifier: MIT
#pragma once
#include "profiles.hpp"
namespace st::edit_cursor {
inline Words independent_names(size_t i){
    require(i<2,"unexpected independent order");
    Words names{"held_routing","held_rust","held_units","held_scope","held_export","held_mounts"};
    if(i)std::reverse(names.begin(),names.end());
    return names;
}
inline field_transfer::Set independent(const StudyProfile& profile,const Json& data){
    using namespace field_transfer;
    require(data.is_object()&&data.size()==3&&count(data.at("version"))==1&&
            data.at("alias")==Text(profile.alias),"unknown independent comparison");
    Set result{Text(profile.alias),Text(profile.title),{}};
    constexpr std::array<u64,6> seeds{43613,70381,91349,85943,26749,57419};
    const size_t rounds = (Text(profile.alias)=="qwen-fast-pair") ? 6 : 4;
    const auto& pairs=data.at("pairs");
    require(pairs.is_array()&&pairs.size()==rounds,"missing independent launch");
    std::set<Text> seen;
    for(size_t i=0;i<rounds;++i){
        const auto& pair=pairs.at(i);
        const auto& rows=pair.at("samples");
        const auto names=independent_names(i%2);
        require(pair.is_object()&&pair.size()==3&&count(pair.at("seed"))==seeds[i]&&
                pair.at("order")==Text(i%2?"BA":"AB"),"wrong order or input seed");
        require(rows.is_array()&&rows.size()==names.size(),"unexpected independent sample count");
        for(size_t j=0;j<names.size();++j){
            const auto& row=rows.at(j);
            require(row.is_object()&&row.size()==6&&row.at("task")==names[j],"unexpected independent case");
            auto& z=result.samples.emplace_back();
            z.seed=seeds[i];z.task=names[j];z.order=i%2;
            z.request=hash_value(row.at("request"));
            z.prompt=count(row.at("prompt"));z.cache=count(row.at("cached"));
            require(z.prompt&&z.prompt<=1048576&&!z.cache&&seen.insert(z.request).second,"invalid or duplicate input");
            z.replies[0]=read_reply(row.at("base"));
            z.replies[1]=read_reply(row.at("trial"));
            const auto& a=z.replies.front();
            require(a.same(z.replies.back()),"independent output mismatch");
            require(a.tokens<=2048&&(!a.ok||(a.finish=="stop"&&!a.tools)),"invalid independent response");
        }
    }
    require(result.samples.size()==6*rounds,"missing responses");
    return result;
}
} // namespace st::edit_cursor
