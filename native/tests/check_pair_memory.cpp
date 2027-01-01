// SPDX-License-Identifier: MIT
#include "../../models/deepseek-v41-flash/memory.hpp"

using namespace st;
using namespace st::pages;

int main(){return command([]{
    const auto dir=root()/"models/deepseek-v41-flash";
    const auto base=json(dir/"memory.json");
    auto files=json(dir/"weights.json");
    auto replay=json(root()/"experiments/dialogue/switches/deepseek.json");
    require(memory_table(false).find("107.03 | **107.92**")!=Text::npos,"unexpected first rank");
    require(memory_table(true).find("102,74 | **103,62**")!=Text::npos,"unexpected second rank");
    require(memory_table(true).find("317,29")!=Text::npos,"unexpected disk budget");
    auto changed=base;
    changed["launches"][3]["gpu_device_used_mib"][0]=108579;
    require(memory_table(changed,files,replay,false).find("106.03–107.03")!=Text::npos,
            "a different reading in reverse order must remain visible");
    auto invalid=[&](const char* path,const Json& value){
        auto log=base;
        log.at(Json::json_pointer(path))=value;
        rejects([&]{memory_table(log,files,replay,false);});
    };
    invalid("/profile","glimmer-pair");
    invalid("/rank_order",Json::array({1,0}));
    invalid("/engram/dimensions/1",1);
    invalid("/gguf_tensor_counts/6",2);
    invalid("/launches/1/seed",0);
    invalid("/launches/2/branch_cache_gib",0);
    invalid("/launches/3/gpu_device_used_mib/0",125000);
    invalid("/launches/0/gpu_device_used_mib",Json::array({102400}));
    invalid("/launches/2/gpu_device_used_mib/1",false);
    files["model"]["files"][6]["size"]=1;
    rejects([&]{memory_table(base,files,replay,true);});
});}
