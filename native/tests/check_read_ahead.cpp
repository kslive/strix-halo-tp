#include "launch.hpp"
using namespace st;

namespace {
Launch plan(View name,View role,View id,Words extra={}) {
    Words args={Text(name),Text(role),"--root","/weights","--rail","mock0"};
    if (!id.empty()) {
        args.push_back("--read-ahead");
        args.push_back(Text(id));
    }
    args.insert(args.end(),extra.begin(),extra.end());
    return Launch(std::move(args));
}
void profiles() {
    const auto all=json(root()/"experiments/read-ahead/profiles.json");
    require(all.size()==7,"one section per decoder");
    for (const auto& [model,profiles]:all.items()) {
        require(profiles.contains("base") && profiles.at("base").at("settings").empty(),"missing baseline");
        for (auto role:{"rank0","rank1"}) {
            const auto base=plan(model,role,"");
            require(base.preview()==plan(model,role,"base").preview(),"baseline changed");
            for (const auto& [name,profile]:profiles.items()) {
                const auto p=plan(model,role,name);
                const auto patch=str(profile.at("patch"));
                auto vars=base.vars;
                for (const auto& [k,v]:profile.at("settings").items()) vars[k]=str(v);
                if (one_of(patch,{"gufo","dense","sliced","payload","price"})) {
                    require(p.engine=="gufo-rx4" && p.binary.parent_path().filename()=="gufo-rx4","trial transport");
                    vars["LD_LIBRARY_PATH"]=p.vars.at("LD_LIBRARY_PATH");
                } else require(p.binary==base.binary,"binary changed");
                require(p.vars==vars && p.argv==base.argv,"unexpected change outside the profile");
                auto has=[&](View marker){return std::find(p.markers.begin(),p.markers.end(),marker)!=p.markers.end();};
                if (patch=="sliced") require(has("STRIX_FFN27")&&has("STRIX_IQ27")&&!has("STRIX_REDUCE27"),"FFN build marker");
                if (patch=="price") require(has("STRIX_DFLASH_COST")&&has("STRIX_PAYLOAD")&&has("STRIX_HINT_COVER"),"price build markers");
                if (patch!="stock") require(!p.markers.empty(),"check custom build markers");
            }
        }
    }
    rejects([]{plan(deep,"rank1","base");});
    rejects([]{plan(fast,"rank0","../invalid");});
    rejects([]{plan(fast,"rank1","wide8");});
    rejects([]{plan(q4,"rank0","base",{"--policy","1"});});
    rejects([]{plan(glm,"rank0","base",{"--experimental-glm-q6","1"});});
}
}
int main(){return command(profiles);}
