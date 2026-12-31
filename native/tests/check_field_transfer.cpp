// SPDX-License-Identifier: MIT
#include "../../experiments/field-transfer/figures.hpp"
#include "../../experiments/field-transfer/engine.hpp"
using namespace st;
int main(){return command([]{
    using namespace field_transfer;
    size_t failures=0;
    for(const auto& r:published()){
        const auto data=json(root()/"experiments/field-transfer"/(r.alias=="glm-pair"?"glm.json":"deepseek.json"));
        require(r.samples.size()==107,"invalid record count");
        auto engine=json(root()/"experiments/field-transfer/results"/(r.alias=="glm-pair"?"glm.json":"deepseek.json"));
        require(verify_engine(r,engine).at("all").n==56,"incomplete engine suite");
        for(size_t j=0;j<2;++j){
            auto wrong=r;
            auto hit=std::find_if(wrong.samples.begin(),wrong.samples.end(),[&](const auto& z){
                return z.group==2&&z.order==j;
            });
            require(hit!=wrong.samples.end(),"missing mixed workload");
            hit->replies[j].first+=3;
            rejects([&]{(void)verify_engine(wrong,engine);});
            hit->request=Text(64,'0');
            hit->replies[j].first-=3;
            rejects([&]{(void)verify_engine(wrong,engine);});
        }
        const auto stats=summarize(r);
        for(const auto& measure:stats)require(measure.wall[0]&&measure.wall[1],"missing timing");
        const std::vector<Set> runs{r};
        for(bool ru:{false,true}){
            require(details(runs,ru).find("form_config")!=Text::npos,"missing independent case");
            for(bool phone:{false,true}){
                const auto picture=chart(runs,ru,phone);
                for(const auto& item:stats)
                    require(picture.find(interval(item,ru))!=Text::npos&&picture.find(change(item.saving(),ru))!=Text::npos,
                            "chart lost a measurement");
            }
        }
        for(unsigned j=0;j<6;++j)for(const auto key:{"base","trial"})for(unsigned k=0;k<23;++k){
            auto broken=data;
            auto& pair=broken.at("pairs").at(j);
            auto& item=pair.at("samples").at(0);
            auto& side=item.at(key);
            switch(k){
                case 0: broken.at("alias")="unknown";break;
                case 1: broken.at("version")=3;break;
                case 2: pair.at("order")=j%2?"AB":"BA";break;
                case 3: pair.at("seed")=0;break;
                case 4: item.at("task")="unknown";break;
                case 5: item.at("prompt")=0;break;
                case 6: item.at("cached")=1048577;break;
                case 7: item.at("request")=Text(64,'x');break;
                case 8: side.at("first")=0;break;
                case 9: side.at("last")=0;break;
                case 10: side.at("wall")=510000001;break;
                case 11: side.at("response")=Text(64,'0');break;
                case 12: side.at("reason")=Text(64,'1');break;
                case 13: side.at("chars")=count(side.at("chars"))+1;break;
                case 14: side.at("reason_chars")=count(side.at("reason_chars"))+1;break;
                case 15: side.at("tokens")=0;break;
                case 16: side.at("tools")=count(side.at("tools"))+1;break;
                case 17: side.at("ok")=!side.at("ok").get<bool>();break;
                case 18: side.at("finish")="invalid";break;
                case 19: side.at("ok")=1;break;
                case 20: side["extra"]=true;break;
                case 21: pair.at("samples").erase(1);break;
                case 22: pair["extra"]=0;break;
            }
            rejects([&]{(void)decode(broken);});
            ++failures;
        }
    }
    std::cout<<failures<<" invalid comparisons rejected\n";
});}
