// SPDX-License-Identifier: MIT
#include "../../models/glm54-pair/allocations.hpp"
using namespace st;
int main(){return command([]{
    const auto dir=root()/"models/glm54-pair";
    auto samples=json(dir/"hardware.json"),api=json(dir/"measurements.json");
    for(bool ru:{false,true}){
        auto t=allocations::table(samples,api,dir,ru);
        require(t.find("| API |")!=Text::npos,"missing serving memory");
    }
    auto reject=[&](auto modify){
        Json data=samples;
        modify(data);
        rejects([&]{(void)allocations::table(data,api,dir,false);});
    };
    reject([](auto& v){v.push_back(v.at(0));});
    reject([](auto& v){v[0]["ready_ms"]=0;});
    reject([](auto& v){v[0]["ranks"].erase(1);});
    reject([](auto& v){v[0]["ranks"][0]["gtt_ready"]=1;});
    reject([](auto& v){v[0]["ranks"][1]["min_ram"]=0;});
    {
        auto measured=samples;
        auto& m=measured[0]["ranks"][0];
        m["during_requests_pages"]=0;
        m["startup_service_peak"]=0;
        m["swap_out_pages"]=11;
        (void)allocations::table(measured,api,dir,false);
        for(auto key:{"startup_service_peak","during_requests_pages"}){
            m[key]=1;
            rejects([&]{(void)allocations::table(measured,api,dir,false);});
            m[key]=0;
            m.erase(key);
            rejects([&]{(void)allocations::table(measured,api,dir,false);});
            m[key]=0;
        }
        m.erase("startup_service_peak");
        m.erase("during_requests_pages");
        rejects([&]{(void)allocations::table(measured,api,dir,false);});
    }
    reject([](auto& v){v[0]["ranks"][0]["swap_out_pages"]=UINT64_MAX;});
    reject([](auto& v){v[0]["ranks"][1]["min_gtt_free"]=UINT64_MAX;});
    reject([](auto& v){v[0]["ranks"][1]["raw"]=1;});
    reject([](auto& v){v[0]["set"]="unknown";});
    reject([](auto& v){v[0]["context"]=0;});
    reject([](auto& v){for(auto& t:v)if(t.at("suite")=="api")t["draft"]=11;});
    reject([](auto& v){v=Json::array();});
    auto bad=json(dir/"weights.json");
    bad["model"]["files"][1]=bad["model"]["files"][0];
    rejects([&]{(void)allocations::target_size(bad);});
});}
