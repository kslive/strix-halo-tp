// SPDX-License-Identifier: MIT
#include "settings.hpp"
using namespace st;
int main(){return command([]{
    auto dir=root()/"experiments/block-schedule/sampling";
    size_t tests=0;
    for(auto& f:fs::directory_iterator(dir)){
        require(f.is_regular_file()&&!f.is_symlink()&&f.path().extension()==".json","expected sampling data");
        const auto data=json(f.path());
        const auto s=paired_settings::verify(data);
        require(s.id==f.path().stem().string()&&s.at("all").n==52,"sampling model or coverage");
        auto alter=[&](auto edit){
            auto m=data;
            edit(m["runs"][1]);
            rejects([&]{paired_settings::verify(m);});
        };
        alter([](Json& pass){pass["initial"]=1097;});
        alter([](Json& pass){pass["order"]="AB";});
        alter([](Json& pass){pass["seed"]=2933;});
        alter([](Json& pass){pass["samples"][1]["request"]=Text(64,'0');});
        alter([](Json& pass){pass["samples"][3]["base"]["reason"]=Text(64,'1');});
        alter([](Json& pass){pass["samples"][4]["patch"]["tokens"]=0;});
        alter([](Json& pass){pass["samples"][5]["patch"]["cached"]=1;});
        alter([](Json& pass){pass["samples"][6]["group"]="other";});
        alter([](Json& pass){pass["samples"].erase(0);});
        for(bool ru:{false,true})require(paired_settings::summary({s},ru).find("52/52")!=Text::npos,"missing results");
        ++tests;
    }
    require(tests>0,"empty sampling study");
});}
