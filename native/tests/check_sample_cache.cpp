// SPDX-License-Identifier: MIT
#include "settings.hpp"
#include "../../experiments/sampled-rows/followup.hpp"
using namespace st;
int main(){
    return command([]{
        using paired_settings::check_response;
        for(auto id:{"a3b","uncensored"}){
            auto archive=json(root()/"experiments/verified-drafts/results"/(Text(id)+".json"));
            auto pair=archive.at("runs").at(0).at("samples").at(0);
            auto copy=pair.at("base");
            const auto t=str(archive.at("alias"));
            auto n=count(pair.at("prompt"));
            const auto k=str(pair.at("task"));
            require(n>1 && count(copy.at("cached"))==0,"invalid source for counter checks");
            check_response(copy,copy,t,n,16384,k,true);
            for(auto reused:std::array<u64,2>{n,n-1}){
                auto a=copy;
                a["cached"]=reused;
                check_response(a,a,t,n,16384,k,true);
                rejects([&]{drafts::verify_pair(a,a,16384,k);});
                rejects([&]{check_response(a,a,t,reused-1,16384,k,true);});
                for(auto mode:{true,false}){
                    rejects([&]{check_response(a,copy,t,n,16384,k,mode);});
                    for(auto alias:{"qwen-fast-pair","qwen-quality-pair","glm-pair","unknown"})
                        rejects([&]{check_response(a,a,alias,n,16384,k,mode);});
                    auto b=a;
                    b["cached"]=-1;
                    rejects([&]{check_response(b,b,t,n,16384,k,mode);});
                    b=a;
                    b["seconds"]=0;
                    rejects([&]{check_response(a,b,t,n,16384,k,mode);});
                }
                auto b=a;
                b["sha256"]=Text(64,'a');
                require(a.at("sha256")!=b.at("sha256"),"bad test digest");
                rejects([&]{check_response(a,b,t,n,16384,k,true);});
                check_response(a,b,t,n,16384,k,false);
            }
        }
        std::cout<<"two cached profiles, full and partial reuse, 68 invalid pairs rejected\n";
    });
}
