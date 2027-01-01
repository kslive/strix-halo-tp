// SPDX-License-Identifier: MIT
#pragma once
#include "verified_profile.hpp"

namespace st::verified_profile {
// Keep the published engine comparison reproducible. Only an explicit
// request for the separate conversation experiment extends the recipe.
inline void defer_short_forks(Recipe& recipe,View id,const fs::path& repo){
    require(id=="glimmer-pair","short-fork deferral was tested on glimmer-pair only");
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
}
} // namespace st::verified_profile
