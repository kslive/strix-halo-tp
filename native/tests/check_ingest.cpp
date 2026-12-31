// SPDX-License-Identifier: MIT
#include "../../experiments/expert-tiles/plot.hpp"
using namespace st;
int main(){
    return command([]{
        const auto src=json(root()/"experiments/expert-tiles/prefill.json");
        const auto series=ingest::read(src);
        for(bool ru:{true,false}){
            for(bool phone:{true,false}){
                const auto svg=ingest::chart(series,ru,phone);
                require(svg.find("LoopAware IQ2")!=Text::npos && svg.find("GLM-5.4")!=Text::npos,
                        "missing GLM tile chart");
            }
            const auto body=ingest::table(series,ru);
            const auto effects=ingest::effects(series,ru);
            require(effects.find("routed")!=Text::npos && effects.find("%")!=Text::npos &&
                    effects.find("—")!=Text::npos,"incomplete input contrast");
            require(body.find("routed")!=Text::npos && body.find("off")!=Text::npos,"incomplete tile table");
        }
        for(unsigned j=0;j<28;++j){
            auto altered=src;
            auto& first=altered.at(0);
            auto& item=first.at("rows").at(0);
            switch(j){
                case 0:first["tiles"]="trace";break;
                case 1:first["tiles"]="routed";break;
                case 2:first["ubatch"]=1536;break;
                case 3:first["rows"].erase(1);break;
                case 4:first["extra"]=true;break;
                case 5:item["request"]=sha256("invalid");break;
                case 6:item["task"]="other";break;
                case 7:item["prompt"]=7376;break;
                case 8:item["cached"]=1;break;
                case 9:item["wall_us"]=0;break;
                case 10:item["first_us"]=item.at("wall_us").get<u64>()+1;break;
                case 11:item["prefill_us"]=0;break;
                case 12:item["prefill_us"]=item.at("first_us").get<u64>()+1;break;
                case 13:item["answer_id"]=Text(64,'x');break;
                case 14:item["answer_id"]=first.at("rows").at(1).at("answer_id");break;
                case 15:item["tokens"]=0;break;
                case 16:item["text"]="unexpected";break;
                case 17:first["rows"][2]["tokens"]=319;break;
                case 18:first["rows"][1]["valid"]=false;break;
                case 19:altered.push_back(first);break;
                case 20:altered.erase(1);break;
                case 21:first["exchange"]="test";break;
                case 22:first["exchange"]="frames";break;
                case 23:first.erase("exchange");break;
                case 24:first["tiles"]="wide";break;
                case 25:altered.at(1)["ubatch"]=2048;break;
                case 26:altered.at(1)["exchange"]="chunk";break;
                case 27:altered.at(1)["exchange"]=1;break;
            }
            rejects([&]{(void)ingest::read(altered);});
        }
    });
}
