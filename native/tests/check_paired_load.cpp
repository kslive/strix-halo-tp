// SPDX-License-Identifier: MIT
#include "transfer_load.hpp"
#include "../../experiments/paired-load/shared_rows.hpp"

using namespace st;
int main(){
    return command([]{
        constexpr unsigned share=strix_relay::kEighths;
        const auto data=json(root()/"experiments/paired-load/starts.json");
        const auto report=relay::verify(data,share);
        require(report.messages==1190 && report.bytes==35838443520ULL &&
                report.primary.n==56 && report.all.n==63+(report.pairs.size()-2)*5,"unexpected test size");
        for(bool ru:{false,true}){
            require(!relay::table(report,ru).empty() && !relay::intro(report,ru).empty(),"missing tables");
            for(bool phone:{false,true}){
                const auto svg=relay::chart(report,ru,phone);
                require(svg.find("</svg>")!=Text::npos && svg.find("DeepSeek")!=Text::npos,"missing chart");
            }
        }
        auto equal=report;
        for(auto& row:equal.pairs)row.before.ready=row.after.ready=80.0;
        auto flat=relay::stability(equal);
        require(flat.low==0 && flat.high==0 && flat.omit_low==0 && flat.omit_high==0,
                "same means need a zero interval");
        for(auto& row:equal.pairs)row.after.ready=row.order=="AB"?20.0:60.0;
        auto balanced=relay::stability(equal);
        require(balanced.low==50 && balanced.high==50 && balanced.omit_low<50 && balanced.omit_high>50,
                "bootstrap must preserve both orders");
        equal.pairs.pop_back();
        rejects([&]{(void)relay::stability(equal);});
        auto reject=[&](auto modify){
            Json sample=data;
            modify(sample);
            rejects([&]{(void)relay::verify(sample,share);});
        };
        reject([](auto& d){d["share"]=0;});
        reject([](auto& d){d["schema"]=2;});
        reject([](auto& d){d["pairs"].erase(0);});
        reject([](auto& d){d["diagnostic"]["moved"]=1;});
        reject([](auto& d){d["diagnostic"]["messages"]=0;});
        reject([](auto& d){d["diagnostic"]["correct"]=8;});
        reject([](auto& d){d["pairs"][1]["seed"]=d["pairs"][0]["seed"];});
        reject([](auto& d){d["pairs"][1]["order"]="AB";});
        reject([](auto& d){d["pairs"][0]["trial"]["ready"]=0;});
        reject([](auto& d){d["pairs"][0]["trial"]["ready"]=150.012;});
        reject([](auto& d){d["pairs"][0]["trial"]["draft"]=2;});
        reject([](auto& d){d["pairs"][0]["trial"]["correct"]=-1;});
        reject([](auto& d){d["pairs"][0]["trial"]["read"][1]=1;});
        reject([](auto& d){d["pairs"][0]["trial"]["read"].erase(0);});
        reject([](auto& d){d["pairs"][0]["trial"]["load_ms"][0]=100;});
        reject([](auto& d){d["pairs"][2]["base"]["moved"]=1;});
        reject([](auto& d){d["pairs"][2]["base"]["messages"]=1;});
        reject([](auto& d){d["pairs"][3]["trial"]["upload"][1]=0;});
        reject([](auto& d){d["requests"][0]["task"]="invalid";});
        reject([](auto& d){d["requests"][0]["pair"]=2;});
        reject([](auto& d){d["requests"][0]["request"]=Text(64,'a');});
        reject([](auto& d){d["requests"][0]["base"]["cached"]=1;});
        reject([](auto& d){d["requests"][0]["trial"]["sha256"]=Text(64,'b');});
        reject([](auto& d){d["requests"][0]["trial"]["reason"]=Text(64,'c');});
        reject([](auto& d){d["requests"][0]["trial"]["calls"]=10000;});
        reject([](auto& d){d["requests"][0]["trial"]["text"]="";});
        reject([](auto& d){d["requests"].erase(0);});
    });
}
