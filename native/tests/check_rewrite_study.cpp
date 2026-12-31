// SPDX-License-Identifier: MIT
#include "../../experiments/repeated-edits/results.hpp"
#include "../../experiments/repeated-edits/overview.hpp"
using namespace st;
int main(){return command([]{
    using namespace repeated_edits;
    size_t failures=0;
    {
        const auto r=published();
        const auto data=json(root()/"experiments/repeated-edits"/"deepseek.json");
        require(r.samples.size()==85,"invalid record count");
        auto engine=json(root()/"experiments/repeated-edits/results"/"deepseek.json");
        require(field_transfer::verify_engine(r,engine).at("all").n==56,"incomplete engine suite");
        for(size_t j=0;j<2;++j){
            auto wrong=r;
            auto hit=std::find_if(wrong.samples.begin(),wrong.samples.end(),[&](const auto& z){
                return z.group==2&&z.order==j;
            });
            require(hit!=wrong.samples.end(),"missing mixed workload");
            hit->replies[j].first+=3;
            rejects([&]{(void)field_transfer::verify_engine(wrong,engine);});
            hit->request=Text(64,'0');
            hit->replies[j].first-=3;
            rejects([&]{(void)field_transfer::verify_engine(wrong,engine);});
        }
        const auto g=totals(r);
        check_gate(g);
        for(unsigned i=0;i<6;++i){
            auto bad=g;
            auto& target=i<2?bad.edits.orders[i]:i==2?bad.controls.valid:
                         i==3?bad.general.all:i==4?bad.combined.orders[0]:bad.combined.valid;
            target.wall[1]=target.wall[0]*2;
            rejects([&]{check_gate(bad);});
        }
        const auto stats=formats(r);
        for(bool ru:{false,true}){
            const auto body=details(r,ru);
            for(const auto& z:stats)
                require(body.find(interval(z,ru,3))!=Text::npos,"missing pair of measurements");
            for(bool phone:{false,true}){
                const auto picture=chart(r,ru,phone);
                for(const auto& item:stats)
                    require(picture.find(interval(item,ru))!=Text::npos&&picture.find(change(item.saving(),ru))!=Text::npos,
                            "chart lost a measurement");
            }
        }
        for(unsigned j=0;j<4;++j)for(const auto key:{"base","trial"})for(unsigned k=0;k<23;++k){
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
            rejects([&]{(void)read_study(broken);});
            ++failures;
        }
    }
    std::cout<<failures<<" invalid comparisons rejected\n";
});}
