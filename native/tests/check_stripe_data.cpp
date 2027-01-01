// SPDX-License-Identifier: MIT
#include "transfer_load.hpp"

using namespace st;
int main(){
    return command([]{
        const auto data=json(root()/"experiments/striped-load/starts.json");
        const auto report=relay::verify_stripes(data);
        require(report.striped && report.messages==12377 && report.bytes==51405422592ULL &&
                report.primary.n==56 && report.all.n==93 && report.pairs.size()==8,
                "unexpected layout or sample count");
        for(bool ru:{false,true}){
            const auto body=relay::table(report,ru);
            require(body.find("SSD 0")!=Text::npos && !relay::intro(report,ru).empty(),"missing tables");
            for(bool phone:{false,true}){
                const auto svg=relay::chart(report,ru,phone);
                require(svg.find("</svg>")!=Text::npos && svg.find("GLM-5.3")!=Text::npos &&
                        svg.find("DeepSeek")==Text::npos,"missing GLM chart");
            }
        }
        auto reject=[&](auto modify){
            Json sample=data;
            modify(sample);
            rejects([&]{(void)relay::verify_stripes(sample);});
        };
        reject([](auto& d){d["alias"]="wrong";});
        reject([](auto& d){d["schema"]=2;});
        reject([](auto& d){d["slots"][1]=7;});
        reject([](auto& d){d["pairs"].erase(0);});
        reject([](auto& d){d["pairs"][1]["seed"]=d["pairs"][0]["seed"];});
        reject([](auto& d){d["pairs"][1]["order"]="AB";});
        reject([](auto& d){d["pairs"][0]["trial"]["ready"]=150.012;});
        reject([](auto& d){d["pairs"][1]["base"]["read"].erase(0);});
        reject([](auto& d){d["pairs"][1]["trial"]["steady"]=1;});
        reject([](auto& d){d["pairs"][3]["trial"]["correct"]=-1;});
        reject([](auto& d){d["pairs"][2]["base"]["direct"][0]=1;});
        for(int i:{0,1,2}){
            auto subject=[&](Json& d)->Json&{
                if(!i)return d["diagnostic"];
                return d["pairs"][3][i==1?"base":"trial"];
            };
            for(View k:{"load_ms","requests","steady","checked","wire","ready"}){
                reject([&](Json& d){
                    auto& v=subject(d)[k];
                    v=v==0?1:0;
                });
            }
            for(View k:{"counts","direct","parts","read","io_us"}){
                for(unsigned j=0;j<(k=="counts"?4u:2u);++j){
                    reject([&](Json& d){
                        auto& v=subject(d)[k][j];
                        v=v==0?1:0;
                    });
                }
            }
        }
        reject([](auto& d){d["requests"][0]["task"]="invalid";});
        reject([](auto& d){d["requests"][0]["pair"]=2;});
        reject([](auto& d){d["requests"][0]["request"]=Text(64,'a');});
        reject([](auto& d){d["requests"][0]["trial"]["sha256"]=Text(64,'b');});
        reject([](auto& d){d["requests"][0]["trial"]["reason"]=Text(64,'c');});
        reject([](auto& d){d["requests"][0]["base"]["calls"]=10000;});
        reject([](auto& d){d["requests"][0]["trial"]["text"]="";});
        reject([](auto& d){d["requests"].erase(0);});
    });
}
