// SPDX-License-Identifier: MIT
#pragma once
#include "verified_profile.hpp"

namespace st::verified_profile {
// Keep the published engine comparison reproducible. Only an explicit
// request for the separate conversation experiment extends the recipe.
inline Tree& append_split(Recipe& recipe,const fs::path& repo){
    auto server=std::find_if(recipe.begin(),recipe.end(),[](const Tree& t){
        return t.engine=="gufo-rx4";
    });
    require(server!=recipe.end(),"missing RX4 server");
    const auto dir=repo/"experiments/dialogue";
    const Step patch{dir/"early-fork.patch",
        "435c4efffe31af2c7219ae0b16dc0d2bd5cc32ae34a113bdc04965c36753d844","",""};
    const Step header{dir/"split_cost.hpp",
        "3812000639d4b5dbad3a6043d32f390b28311868f0efff37a7db378151105c16",
        "src/serving/text/split_cost.hpp",""};
    check_file(patch.file,patch.digest);
    check_file(header.file,header.digest);
    const Text source="src/serving/text/text_model_runner.cpp";
    require(!server->outputs.contains(header.copy) && !server->outputs.contains(source),
            "this overlay would replace a measured step");
    server->steps.push_back(patch);
    server->steps.push_back(header);
    server->outputs.emplace(source,
        "f13fdcb1c4cdca1553e44ff79b9984b2e46bf84088e5d00dc30da905bff44504");
    server->outputs.emplace(header.copy,header.digest);
    return *server;
}

inline void defer_short_forks(Recipe& recipe,View id,const fs::path& repo){
    require(id=="glimmer-pair","short-fork deferral was tested on glimmer-pair only");
    append_split(recipe,repo);
}

// Keep the baseline recipes intact. Each published profile is paired with
// the exact source, overlay and output hashes used in its measurements.
inline void defer_short_turns(Recipe& recipe,View id,const fs::path& repo){
    struct Extension {View id,dir,patch,header,output;};
    constexpr Extension approved[]={
        {"qwen-fast-pair","keep-on-switch",
         "1eb44b34aa5abff8f08b1c2a65bfd34749b28ad13eb9f061258b132bdbe9c710",
         "ef168c70ae1b9f187ee7c4ef567a52d67889685ef899b0ec62a65a85947b6bfc",
         "72e92d889a21bdb88cfa40322ac214bcfd07a57b87812347d3a23879f7d2c1e9"},
        {"qwen-quality-pair","keep-on-switch",
         "1eb44b34aa5abff8f08b1c2a65bfd34749b28ad13eb9f061258b132bdbe9c710",
         "ef168c70ae1b9f187ee7c4ef567a52d67889685ef899b0ec62a65a85947b6bfc",
         "72e92d889a21bdb88cfa40322ac214bcfd07a57b87812347d3a23879f7d2c1e9"},
    };
    const auto item=std::find_if(std::begin(approved),std::end(approved),
                                 [&](const auto& e){return e.id==id;});
    require(item!=std::end(approved),"no measured short-turn extension for this profile");
    const auto dir=repo/"experiments/dialogue"/Text(item->dir);
    const Step patch{dir/(Text(item->dir)+".patch"),Text(item->patch),"",""};
    const Step header{dir/"reply_anchor.hpp",Text(item->header),
                      "src/serving/text/reply_anchor.hpp",""};
    check_file(patch.file,patch.digest);
    check_file(header.file,header.digest);
    auto& server=append_split(recipe,repo);
    const Text source="src/serving/text/component_text_cache.cpp";
    require(!server.outputs.contains(source) && !server.outputs.contains(header.copy),
            "this overlay would replace a measured step");
    server.steps.push_back(patch);
    server.steps.push_back(header);
    server.outputs.emplace(source,Text(item->output));
    server.outputs.emplace(header.copy,header.digest);
}
} // namespace st::verified_profile
