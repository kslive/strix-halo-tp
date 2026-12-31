// SPDX-License-Identifier: MIT
#include "../../experiments/paired-upload/trials.hpp"
using namespace st;
int main(){
    return command([]{
        const auto src=json(root()/"experiments/paired-upload/probes.json");
        const auto rows=upload::examine(src);
        for(bool ru:{true,false}){
            const auto body=upload::comparison(rows,ru);
            require(body.find("11/11")!=Text::npos && body.find("IQ2")!=Text::npos &&
                    body.find("IQ1M")!=Text::npos && body.find("range")!=Text::npos,
                    "incomplete GLM comparison");
        }
        for(bool iq2:{false,true}){
            const View model=iq2?"IQ2":"IQ1M";
            const auto series=json(root()/"experiments/paired-upload"/(iq2?"twins.json":"routing.json"));
            rejects([&]{upload::route_pairs(src,series,iq2?"IQ1M":"IQ2");});
            const auto routes=upload::route_pairs(src,series,model);
            for(bool ru:{true,false}){
                const auto body=upload::route_table(routes,ru);
                require(body.find(ru?"Совместно":"Grouped")!=Text::npos && body.find(ru?"Обычно":"Control")!=Text::npos,
                        "incomplete route comparison");
            }
            for(unsigned j=0;j<16;++j){
                auto bad=series;
                auto& a=bad.at(1);
                auto& row=a.at("rows").at(0);
                switch(j){
                    case 0:bad.erase(0);break;
                    case 1:a["group"]=false;break;
                    case 2:a["group"]=1;break;
                    case 3:bad.at(3)["group"]=true;break;
                    case 4:a["metadata"]=true;break;
                    case 5:bad.at(0)["rows"]=bad.at(1).at("rows");break;
                    case 6:a["rows"]=bad.at(2).at("rows");break;
                    case 7:a["rows"].erase(0);break;
                    case 8:row["answer_id"]=Text(64,'a');break;
                    case 9:row["proposed"]=0;break;
                    case 10:row["accepted"]=0;break;
                    case 11:row["valid"]=false;break;
                    case 12:row["task"]="other";break;
                    case 13:row["last_us"]=1;break;
                    case 14:row["tokens"]=1;break;
                    case 15:bad=nullptr;break;
                }
                rejects([&]{upload::route_pairs(src,bad,model);});
            }
        }
        for(unsigned i=0;i<22;++i){
            auto bad=src;
            auto& first=bad.at(0);
            auto& r=first.at("rows").at(0);
            switch(i){
                case 0:first["graph"]="unknown";break;
                case 1:first["set"]="iq2";break;
                case 2:first["draft"]=4;break;
                case 3:first["rows"].erase(0);break;
                case 4:first["extra"]=true;break;
                case 5:r["proposed"]=3;break;
                case 6:r["accepted"]=1;break;
                case 7:r["tokens"]=319;break;
                case 8:r["first_us"]=0;break;
                case 9:r["last_us"]=r.at("first_us");break;
                case 10:r["wall_us"]=0;break;
                case 11:r["wall_us"]=600000001;break;
                case 12:r["valid"]=false;break;
                case 13:r["task"]="unknown";break;
                case 14:r["answer_id"]=Text(64,'x');break;
                case 15:r["answer_id"]=first.at("rows").at(1).at("answer_id");break;
                case 16:bad.push_back(first);break;
                case 17:for(auto& x:bad)x["draft"]=0;break;
                case 18:r["tokens"]=-1;break;
                case 19:r["content"]="unexpected";break;
                case 20:bad.erase(0);break;
                case 21:for(auto& x:bad)if(count(x.at("draft")))x["rows"][0]["proposed"]=2000000;break;
            }
            rejects([&]{upload::examine(bad);});
        }
    });
}
