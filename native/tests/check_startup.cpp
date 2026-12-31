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
        auto repeat=path.parent_path().parent_path()/"retests"/path.filename();
        if(fs::exists(repeat)){
            require(profile.runs.size()==4,"load retests not counted");
            auto extra=json(repeat);
            auto invalid=[&](auto alter){
                auto original=startup::verify(data);
                auto broken=extra;
                alter(broken);
                bool caught=false;
                try{startup::include_retests(original,broken);}catch(const std::exception&){caught=true;}
                require(caught && original.runs.size()==2,"accepted invalid retest");
            };
            invalid([](auto& d){d["model"]="other";});
            invalid([](auto& d){d["alias"]="other";});
            invalid([](auto& d){d["runs"][1]["order"]="AB";});
            invalid([](auto& d){d["runs"][1]["seed"]=d["runs"][0]["seed"];});
            invalid([](auto& d){d["runs"][0]["base"].erase(0);});
            invalid([](auto& d){d["runs"][1]["patch"][0]["load_ms"]=0;});
            invalid([](auto& d){d["runs"][0]["samples"][1]["task"]="tool";});
            invalid([](auto& d){d["runs"][1]["samples"][0]["request"]="";});
            invalid([](auto& d){d["runs"][0]["samples"][1]["patch"]["sha256"]=Text(64,'a');});
            auto original=startup::verify(data);
            extra["runs"][0]["patch"][1]["load_ms"]=3599000;
            startup::include_retests(original,extra);
            require(original.runs.size()==4 && original.saved()<0,"slower retest missing from mean");
        }
        require(profile.seconds(true)>0 && profile.gib(false)>0 && profile.rows>0,"empty startup data");
    }
    for(bool ru:{false,true}){
        require(!startup::table(all,ru).empty(),"empty startup table");
        for(bool phone:{false,true})
            require(startup::chart(all,ru,phone).find("</svg>")!=Text::npos,"missing startup chart");
    }
});}
