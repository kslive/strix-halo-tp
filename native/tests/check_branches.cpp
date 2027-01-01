// SPDX-License-Identifier: MIT
#include "dialogue.hpp"
using namespace st;
int main(){return command([]{
    const auto list=dialogue::published();
    unsigned checked=0;
    for(const auto& item:list){
        const auto path=root()/"experiments/dialogue/switches"/(item.id+".json");
        if(!fs::exists(path))continue;
        ++checked;
        const auto data=json(path);
        dialogue::verify_switch(data,item);
        auto reject=[&](auto change){
            auto copy=data;
            change(copy);
            require(copy!=data,"mutation was a no-op");
            rejects([&]{dialogue::verify_switch(copy,item);});
        };
        reject([](Json& d){d.at("allocated_gib")=8;});
        reject([](Json& d){d["runs"][1]["seed"]=d["runs"][0]["seed"];});
        reject([](Json& d){d["runs"][1]["order"]="AB";});
        reject([](Json& d){d["runs"][0]["samples"].erase(1);});
        reject([](Json& d){d["runs"][0]["ram"][1]["swap_out"]=1;});
        reject([](Json& d){d["runs"][1]["off"][0]["free_kib"]=42;});
        reject([](Json& d){d["runs"][0]["samples"][0]["group"]="return";});
        reject([](Json& d){d["runs"][1]["samples"][0]["request"]=Text(64,'a');});
        reject([](Json& d){d["runs"][0]["samples"][1]["ram"]["reason"]=Text(64,'b');});
        reject([](Json& d){d["runs"][1]["samples"][0]["off"]["cached"]=1;});
        reject([](Json& d){d["runs"][0]["samples"][4]["ram"]["seconds"]=600.0;});
        reject([](Json& d){
            auto& turn=d["runs"][0]["samples"][0];
            for(auto side:{"off","ram"})turn[side]["sha256"]=sha256("stale");
        });
        reject([](Json& d){
            for(auto& run:d.at("runs"))for(auto& sample:run.at("samples"))
                if(sample.at("group")=="return"){
                    sample["ram"]["cached"]=0;
                    sample["ram"]["processed"]=sample.at("prompt");
                }
        });
        reject([](Json& d){d["ordinary"]["samples"].erase(0);});
        reject([](Json& d){d["ordinary"]["off"][0]["swap_out"]=2;});
        reject([](Json& d){d["ordinary"]["samples"][0]["request"]=Text(64,'f');});
        reject([](Json& d){d["ordinary"]["samples"][1]["ram"]["last"]=0;});
        reject([](Json& d){d["ordinary"]["samples"][0]["ram"]["seconds"]=600;});
        reject([](Json& d){d["ordinary"]["samples"][2]["off"]["calls"]=500;});
        reject([](Json& d){d["ordinary"]["samples"][3]["ram"]["processed"]=0;});
        reject([](Json& d){d["ordinary"]["samples"].back()["ram"]["sha256"]=Text(64,'c');});
        if(item.id=="muse"){
            reject([](Json& d){d.erase("equal_cache");});
            reject([](Json& d){d["equal_cache"]["gib_per_rank"]=2;});
            reject([](Json& d){d["equal_cache"]["runs"][1]["seed"]=8161;});
            reject([](Json& d){d["equal_cache"]["runs"][1]["samples"][1]["captures"][1]=2;});
            reject([](Json& d){d["equal_cache"]["runs"][0]["samples"][2]["request"]=Text(64,'c');});
            reject([](Json& d){d["equal_cache"]["runs"][0]["samples"][0]["stock"]["seconds"]=0;});
            reject([](Json& d){d["equal_cache"]["runs"][1]["patched"][0]["swap_out"]=1;});
            reject([](Json& d){d["equal_cache"]["runs"][0]["samples"][0]["patched"]["sha256"]=Text(64,'a');});
            reject([](Json& d){
                for(auto& row:d["equal_cache"]["runs"][0]["samples"])
                    if(row.at("captures").at(0)==2)row["captures"][0]=1;
            });
        }
        if(item.id.starts_with("flash-")){
            reject([](Json& d){d.erase("screen");});
            reject([](Json& d){d["compatibility"][1]["order"]="AB";});
            reject([](Json& d){d["compatibility"][1]["samples"].erase(0);});
            reject([](Json& d){d["compatibility"][0]["samples"][0]["stock"]["processed"]=0;});
            reject([](Json& d){d["compatibility"][1]["samples"][0]["patched"]["seconds"]=600;});
            reject([](Json& d){
                auto& row=d["compatibility"][1]["samples"][2];
                for(auto mode:{"stock","patched"})row[mode]["sha256"]=sha256("changed");
            });
            reject([](Json& d){d["screen"]["runs"][1]["ram"][0]["swap_out"]=1;});
            reject([](Json& d){d["screen"]["runs"][0]["samples"][1]["ram"]["reason"]=Text(64,'c');});
            reject([](Json& d){d["equal_cache"]["gib_per_rank"]=1;});
            reject([](Json& d){d["equal_cache"]["runs"][0]["samples"][0]["patched"]["sha256"]=Text(64,'a');});
            reject([](Json& d){d["equal_cache"]["runs"][1]["stock"][0]["swap_out"]=1;});
            reject([](Json& d){d["equal_cache"]["runs"][0]["samples"][1]["patched"]["seconds"]=600;});
            reject([](Json& d){
                for(auto& run:d["equal_cache"]["runs"])for(auto& sample:run["samples"]){
                    sample["patched"]["visible"]=sample["patched"]["seconds"];
                }
            });
        }
        auto poor=item;
        if(item.id.starts_with("flash-"))poor.id="wrong-profile";
        else poor.branch=poor.direct;
        rejects([&]{dialogue::verify_switch(data,poor);});
        for(bool ru:{false,true}){
            const auto view=dialogue::switches(list,ru);
            require(view.find(item.model)!=Text::npos && view.find("/72")!=Text::npos &&
                    view.find("/27")!=Text::npos,"missing independent trial");
        }
    }
    require(checked,"no branch trials");
});}
