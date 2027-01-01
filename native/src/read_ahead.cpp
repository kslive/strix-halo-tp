// SPDX-License-Identifier: MIT
// One named, measured setting on both ranks. Do not import arbitrary process variables.
#include "launch.hpp"

namespace st {
namespace {
constexpr View dense27="qwen38-27b", quality="qwen38-flash-next-q4";

bool allowed(View model, View patch, View key, View value) {
    auto cap=[&]{return value.size()==1 && value.front()>='1' && value.front()<='8';};
    if (model==glm) {
        if (key=="STRIX_GLM_Q6_ROWS") return one_of(patch,{"laguna-q6","laguna"}) && value=="1";
        if (patch!="laguna") return false;
        if (key=="STRIX_KDA_STEP") return one_of(value,{"1","2","4","8"});
        if (key=="STRIX_KDA_GROUPS") return one_of(value,{"10","20","40","80","160"});
        return one_of(key,{"STRIX_KDA_MIB","STRIX_ROUTER_MIB"}) && (value=="0" || cap());
    }
    if (model==dense27) {
        if (key=="STRIX_IQ27") return patch=="sliced" && one_of(value,{"1","2"});
        if (key=="STRIX_FFN27") return patch=="sliced" && one_of(value,{"1","2","3"});
        if (key=="STRIX_REDUCE27") return patch=="dense" && one_of(value,{"20","40","80"});
        if (key=="GUFO_MS_TP_PRIME27") return cap();
        if (key=="GUFO_MS_TP_DRAFT_COST") return one_of(value,{"30","50","68","85","130"});
        return one_of(key,{"GUFO_MS_TP_FAST_ADD","GUFO_MS_TP_WIDEADD"}) && value=="1";
    }
    if (patch=="price" && key=="STRIX_DFLASH_COST") {
        const char family=model==q4?'1':model==uncensored?'2':model==fast?'3':'4';
        return value.size()==2 && value[0]==family && value[1]>='1' && value[1]<='3';
    }
    if ((patch=="payload" || patch=="price") && key=="STRIX_PAYLOAD") return model!=muse && one_of(value,{"1","2","3","4"});
    if (one_of(patch,{"gufo","payload","price"})) {
        if (key=="STRIX_HINT_STEP") return one_of(value,{"1","2","4","8"});
        if (key=="STRIX_HINT_GROUPS") return one_of(value,{"10","20","40","80"});
        if (model!=muse && one_of(key,{"STRIX_FFN_MIB","STRIX_NEXT_MIB"})) return cap();
    }
    if (model==muse && key=="GUFO_MS_TP_MUCOST") return one_of(value,{"1","2","3"});
    if (model==muse) return key=="GUFO_MS_TP_WARMU" && one_of(value,{"1","2","3","4"});
    if (key=="GUFO_MS_TP_WARM_MB") return cap();
    if (key=="GUFO_MS_TP_COVER") return value=="1";
    if (key=="GUFO_MS_TP_PUSH") return one_of(model,{fast,quality}) && value=="128";
    if (key=="GUFO_MS_TP_TABLE") {
        if (model==fast) return one_of(value,{"1r","1c"});
        if (model==quality) return one_of(value,{"2r","2c"});
        return one_of(value,{"0c","0r"});
    }
    return false;
}
}

bool Launch::flash_snapshots() const {
    return (model==fast && args.get("--read-ahead")=="line6") ||
           (model==quality && args.get("--read-ahead")=="width-fixed");
}

void Launch::read_ahead(){
    require(one_of(model,{fast,quality,dense27,q4,uncensored,muse,glm}) &&
            one_of(role,{"rank0","rank1"}),"unsupported read-ahead model or rank");
    for (const auto& opt:args.flags)
        require(one_of(opt.first,{"--read-ahead","--root","--rail","--build","--rocm","--sockets","--run"}) ||
                (opt.first=="--branch-cache" && (flash_snapshots() ||
                 (model==muse && args.need("--read-ahead")=="stride-draft"))),
                "use read-ahead profiles in isolation");
    const auto& id=args.need("--read-ahead");
    const auto profiles=json(root()/"experiments/read-ahead/profiles.json");
    require(profiles.contains(model) && profiles.at(model).contains(id),"unknown read-ahead profile");
    const auto& spec=profiles.at(model).at(id);
    const auto variant=str(spec.at("patch"));
    const auto& flags=spec.at("settings");
    require(spec.size()==2 && flags.is_object(),"invalid read-ahead profile");
    if (model==glm)
        require(one_of(variant,{"laguna-q6","laguna"}) && flags.contains("STRIX_GLM_Q6_ROWS") &&
                (variant!="laguna-q6" || flags.size()==1),"expected GLM Q6_K baseline");
    if (variant!="stock") {
        if (model==glm) {
            require(engine=="laguna","GLM needs the Laguna engine");
            if (variant=="laguna"){
                markers.push_back("STRIX_KDA_BUDGET");
                markers.push_back("STRIX_KDA_READ");
            }
        } else {
            // These trials use the same four-window transport for both ranks.
            require(model==dense27 ? one_of(variant,{"dense","sliced"}) :
                    variant=="gufo" || (one_of(variant,{"payload","price"}) && model!=muse),"wrong Gufo patch");
            if (variant=="sliced") markers.push_back("STRIX_IQ27");
            if (variant=="price") markers.push_back("STRIX_DFLASH_COST");
            if (variant=="price" || variant=="payload") markers.push_back("STRIX_PAYLOAD");
            engine="gufo-rx4";
            markers.push_back(variant=="sliced"?"STRIX_FFN27":model==dense27?"STRIX_REDUCE27":"STRIX_HINT_COVER");
        }
    }
    for (const auto& [key,v]:flags.items()) {
        auto value=str(v);
        require(allowed(model,variant,key,value),"unsupported read-ahead setting");
        vars[key]=value;
        markers.push_back(key);
    }
}
}
