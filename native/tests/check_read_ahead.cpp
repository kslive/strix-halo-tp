#include "launch.hpp"
#include "pages.hpp"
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
        require(profiles.contains("base"),"missing baseline");
        const auto& flags=profiles.at("base").at("settings");
        if(model==glm) require(flags==Json{{"STRIX_GLM_Q6_ROWS","1"}} &&
                                profiles.at("base").at("patch")=="laguna-q6","GLM baseline missing Q6_K");
        else require(flags.empty(),"unexpected baseline flags");
        for (auto role:{"rank0","rank1"}) {
            const auto base=plan(model,role,"");
            if(model!=glm) require(base.preview()==plan(model,role,"base").preview(),"baseline changed");
            for (const auto& [name,profile]:profiles.items()) {
                const auto p=plan(model,role,name);
                const auto patch=str(profile.at("patch"));
                const auto doc=pages::recipe(model,name,profile);
                const auto build=p.binary.parent_path().filename().string();
                const auto folder="read-"+model+"-"+name;
                require(doc.find("bash tools/build.sh "+build+"\n")!=Text::npos,"missing build command");
                require(doc.find("native/build/launch "+model+" \"$ROLE\"")!=Text::npos&&
                        doc.find("--build \"$PWD/build/"+folder+"\" --read-ahead "+name+"\n")!=Text::npos,
                        "launch example does not select this build and profile");
                const auto with_path=plan(model,role,name,{"--build","/test/"+folder});
                require(with_path.binary==fs::path("/test")/folder/build/"gufo","launch recipe binary");
                for(const auto& [key,v]:profile.at("settings").items())
                    require(doc.find("\n"+key+"="+str(v)+"\n")!=Text::npos,"missing setting in recipe");
                const auto apply="bash experiments/read-ahead/apply.sh \"$SRC_DIR/"+build+"\" ";
                if(patch=="stock")require(doc.find("apply.sh")==Text::npos,"unexpected patch");
                else require(doc.find(apply+patch+"\n")!=Text::npos,"missing profile patch");
                if(patch=="payload"||patch=="price")
                    require(doc.find(apply+"gufo\n")<doc.find(apply+"payload\n"),"wrong reader patch order");
                if(patch=="price")
                    require(doc.find(apply+"payload\n")<doc.find(apply+"price\n"),"wrong width patch order");
                auto vars=base.vars;
                for (const auto& [k,v]:profile.at("settings").items()) vars[k]=str(v);
                if (one_of(patch,{"gufo","dense","sliced","payload","price"})) {
                    require(p.engine=="gufo-rx4" && p.binary.parent_path().filename()=="gufo-rx4","trial transport");
                    vars["LD_LIBRARY_PATH"]=p.vars.at("LD_LIBRARY_PATH");
                } else require(p.binary==base.binary,"binary changed");
                require(p.vars==vars && p.argv==base.argv,"unexpected change outside the profile");
                auto has=[&](View marker){return std::find(p.markers.begin(),p.markers.end(),marker)!=p.markers.end();};
                if(model==glm){
                    require(p.vars.at("STRIX_GLM_Q6_ROWS")=="1" && has("STRIX_GLM_Q6_ROWS") &&
                            !p.vars.contains("GUFO_MS_TP_TIMING"),"GLM mode or instrumentation changed");
                    require(has("STRIX_KDA_BUDGET")==(patch=="laguna") &&
                            has("STRIX_KDA_READ")==(patch=="laguna"),"GLM read markers");
                }
                if (patch=="sliced") require(has("STRIX_FFN27")&&has("STRIX_IQ27")&&!has("STRIX_REDUCE27"),"FFN build marker");
                if (patch=="price") require(has("STRIX_DFLASH_COST")&&has("STRIX_PAYLOAD")&&has("STRIX_HINT_COVER"),"price build markers");
                if (patch!="stock") require(!p.markers.empty(),"check custom build markers");
            }
        }
    }
    rejects([]{pages::recipe("invalid/profile","base",Json{});});
    rejects([]{pages::recipe(q4,"bad profile",Json{});});
    rejects([]{plan(deep,"rank1","base");});
    rejects([]{plan(fast,"rank0","../invalid");});
    rejects([]{plan(fast,"rank1","wide8");});
    rejects([]{plan(q4,"rank0","base",{"--policy","1"});});
    rejects([]{plan(glm,"rank0","base",{"--experimental-glm-q6","1"});});
}
}
int main(){return command(profiles);}
