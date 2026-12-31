// SPDX-License-Identifier: MIT
// Compare two uninstrumented one-client GLM runs. Check counts from the raw rows.
#include "pages.hpp"
#include <cmath>
using namespace st;
namespace {
Json tally(const Json& capture){
    (void)pages::glm54_api(capture);
    const auto& groups=capture.at("sets");
    const auto& free=groups.at("speed");
    const auto& rows=free.at("rows");
    std::vector<double> rates,end_to_end,latencies;
    unsigned matches=0,passed=0;
    for(size_t i=0;i<20;++i){
        const auto j=19-i;
        const auto& a=rows.at(i);
        const auto& b=rows.at(j);
        require(free.at("requests").at(i)==free.at("requests").at(j)&&
                a.at(0)==b.at(0)&&a.at(1)==b.at(1)&&!count(free.at("cached").at(i)),
                "GLM reversed prompts or cache changed");
        if(i<10&&a.at(6)==b.at(6))++matches;
        const auto first=real(a.at(3)),end=real(a.at(4));
        rates.push_back(319/(end-first));end_to_end.push_back(320/end);latencies.push_back(first*1000);
    }
    for(const Text name:{"smoke","quality"})
        for(const auto& item:groups.at(name).at("rows"))passed+=item.at(7).get<bool>();
    auto milli=[](const auto& values){return std::llround(1000*median(values));};
    return Json{{"matched",matches},{"passed",passed},{"decode_milli",milli(rates)},
                {"overall_milli",milli(end_to_end)},{"ttft_us",milli(latencies)}};
}
bool same_fields(const Json& want,const Json& found){
    if(!want.is_object()||!found.is_object()||want.size()!=found.size())return false;
    for(const auto& item:want.items()){
        if(!found.contains(item.key()))return false;
        const auto& a=item.value();
        const auto& b=found.at(item.key());
        if((a.is_number_integer()?!b.is_number_integer():b.type()!=a.type())||a!=b)return false;
    }
    return true;
}
void compare(const Json& before,const Json& data){
    require(data.is_object()&&data.size()==3,"missing stability evidence");
    auto after=data.at("capture");
    auto& config=after.at("settings");
    require(config.at("mask")=="hidden-columns","wrong shader");
    config.erase("mask");
    require(same_fields(before.at("settings"),config)&&config.at("edit")=="sampled"&&config.at("cache")==0&&
            after.at("context")==before.at("context"),"expected only a shader change");
    require(same_fields(tally(before),data.at("before"))&&same_fields(tally(after),data.at("after")),"summary mismatch");
    for(const Text name:{"speed","smoke","quality"}){
        const auto& a=before.at("sets").at(name);
        const auto& b=after.at("sets").at(name);
        require(a.at("cached")==b.at("cached")&&a.at("requests")==b.at("requests"),"inputs changed");
        for(size_t i=0;i<a.at("rows").size();++i)
            require(a.at("rows").at(i).at(1)==b.at("rows").at(i).at(1),"different number of input tokens");
    }
}
}
int main(){
    return command([]{
        const auto base=json(root()/"models/glm54-pair/measurements.json");
        const auto data=json(root()/"experiments/hidden-kv/stability.json");
        compare(base,data);
        auto reordered=data;
        auto move_last=[](auto& object,const Text& key){
            const auto v=object.at(key);
            object.erase(key);
            object[key]=v;
        };
        move_last(reordered["capture"]["settings"],"cache");
        move_last(reordered["before"],"decode_milli");
        move_last(reordered["after"],"matched");
        compare(base,reordered);
        for(unsigned i=0;i<21;++i){
            auto bad=data;
            auto& capture=bad["capture"];
            auto& speed=capture["sets"]["speed"];
            switch(i){
                case 0:capture["context"]=1;break;
                case 1:capture["settings"].erase("mask");break;
                case 2:capture["settings"]["mask"]="";break;
                case 3:capture["settings"]["draft"]=0;break;
                case 4:capture["settings"]["cache"]=512;break;
                case 5:speed["cached"][12]=1;break;
                case 6:speed["requests"][1]="";break;
                case 7:speed["rows"][3][2]=319;break;
                case 8:speed["rows"][16][1]=1;break;
                case 9:speed["rows"][4][3]=0;break;
                case 10:bad["after"]["decode_milli"]=0;break;
                case 11:bad["after"]["overall_milli"]=0;break;
                case 12:bad["after"]["ttft_us"]=0;break;
                case 13:bad["before"]["matched"]=11;break;
                case 14:bad["after"]["passed"]=53;break;
                case 15:capture["sets"]["smoke"]["rows"].erase(0);break;
                case 16:capture["sets"]["quality"]["rows"][0][7]=nullptr;break;
                case 17:capture["settings"]["draft"]=3.0;break;
                case 18:bad["before"]["matched"]=0.0;break;
                case 19:bad["after"]["passed"]=real(data.at("after").at("passed"));break;
                default:bad["unexpected"]=true;
            }
            bool rejected=false;
            try{compare(base,bad);}catch(const std::exception&){rejected=true;}
            require(rejected,"accepted a malformed GLM comparison");
        }
        std::cout<<"GLM stability, 2 x 72 requests, 21 malformed comparisons rejected. "
                 <<data.at("before")<<" -> "<<data.at("after")<<'\n';
    });
}
