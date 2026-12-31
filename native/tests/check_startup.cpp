// SPDX-License-Identifier: MIT
#include "startup.hpp"
using namespace st;
int main(){return command([]{
    auto all=startup::published();
    for(auto& profile:all){
        auto path=root()/"experiments/fast-start/results"/(profile.id+".json");
        auto data=json(path);
        auto reject=[&](auto alter){
            auto broken=data;
            alter(broken);
            bool caught=false;
            try{(void)startup::verify(broken);}catch(const std::exception&){caught=true;}
            require(caught,"accepted corrupt startup comparison");
        };
        reject([](auto& d){d["runs"][0]["samples"].erase(0);});
        reject([](auto& d){d["runs"].push_back(d["runs"].at(1));});
        reject([](auto& d){auto& a=d["runs"][1]["samples"]; a[2].swap(a[4]);});
        reject([](auto& d){d["audit"][0]["miss"]=1;});
        reject([](auto& d){d["audit"][1]["checked"]=0;});
        reject([](auto& d){d["audit"][0]["src"]=123;});
        reject([](auto& d){d["runs"][0]["patch"][1]["read_bytes"]=1;});
        reject([](auto& d){d["runs"][0]["base"][1]["load_ms"]=0;});
        reject([](auto& d){d["runs"][1]["seed"]=d["runs"][0]["seed"];});
        reject([](auto& d){for(auto& t:d["runs"])t["order"]="AB";});
        reject([](auto& d){d["runs"][0]["samples"][1]["patch"]["tokens"]=0;});
        reject([](auto& d){d["runs"][0]["samples"][2]["request"]="";});
        reject([](auto& d){d["runs"][0]["samples"][3]["patch"]["sha256"]=Text(64,'a');});
        reject([](auto& d){d["runs"][1]["samples"][2]["patch"]["reason"]=Text(64,'a');});
        reject([](auto& d){d["runs"][1]["samples"][2]["base"]["cached"]=1;});
        require(profile.seconds(true)>0 && profile.gib(false)>0 && profile.rows>0,"empty startup data");
    }
    for(bool ru:{false,true}){
        require(!startup::table(all,ru).empty(),"empty startup table");
        for(bool phone:{false,true})
            require(startup::chart(all,ru,phone).find("</svg>")!=Text::npos,"missing startup chart");
    }
});}
