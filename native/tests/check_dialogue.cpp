// SPDX-License-Identifier: MIT
#include "dialogue.hpp"
using namespace st;
int main(){return command([]{
    auto all=dialogue::published();
    for(const auto& item:all){
        auto path=root()/"experiments/dialogue/results"/(item.id+".json");
        auto data=json(path);
        require(item.all.n==20 && item.ab.n==item.ba.n && item.direct.n==9 && item.branch.n==5 && item.follow.n==14 &&
                item.all.base.tokens==item.all.patch.tokens,"matched dialogue trials");
        auto mutate=[&](auto action){
            auto altered=data;
            action(altered);
            require(altered!=data,"mutation was a no-op");
            rejects([&]{dialogue::inspect(altered);});
        };
        mutate([](Json& v){v["runs"][1]["order"]="AB";});
        mutate([](Json& v){v["runs"][0]["samples"].erase(1);});
        mutate([](Json& v){v["runs"][0]["ram"][1]["swap_out"]=1;});
        mutate([](Json& v){v["runs"][0]["ram"][0]["free_kib"]=42;});
        mutate([](Json& v){v["runs"][0]["samples"][0]["off"]["cached"]=1;});
        mutate([](Json& v){v["runs"][0]["samples"][0]["request"]=Text(64,'a');});
        mutate([](Json& v){v["runs"][1]["samples"][2]["off"]["processed"]=0;});
        // A live continuation may reuse input with the snapshot store off.
        auto live=data;
        auto& next=live["runs"][0]["samples"][1];
        next["off"]["cached"]=1;
        next["off"]["processed"]=count(next.at("prompt"))-1;
        dialogue::inspect(live);
        auto no_hits=data;
        for(auto& row:no_hits["runs"][1]["samples"]){
            row["ram"]["cached"]=0;
            row["ram"]["processed"]=row["prompt"];
        }
        dialogue::inspect(no_hits);
        rejects([&]{dialogue::verify(no_hits);});
        mutate([](Json& v){
            // Mirroring a wrong answer on both sides must still fail.
            for(auto side:{"off","ram"})
                v["runs"][0]["samples"][0][side]["sha256"]=sha256("wrong");
        });
        mutate([](Json& v){
            for(auto side:{"off","ram"}){
                v["runs"][0]["samples"][0][side]["reason_chars"]=123456;
                v["runs"][0]["samples"][0][side]["reason"]=sha256("");
            }
        });
        mutate([](Json& v){
            for(auto side:{"off","ram"}){
                auto& rows=v["runs"][0]["samples"];
                rows[7][side]["sha256"]=rows[0][side]["sha256"];
                rows[7][side]["ok"]=true;
            }
        });
        for(auto k:{"visible","first","seconds","cached","processed","sha256","finish","reason","ok","tokens"}){
            mutate([&](Json& v){
                auto& field=v["runs"][0]["samples"][0]["ram"][k];
                if(field.is_string())field=k==View("finish")?"length":Text(64,'e');
                else if(field.is_boolean())field=!field.get<bool>();
                else field=-1;
            });
        }
    }
    for(bool ru:{false,true}){
        auto display=dialogue::table(all,ru);
        for(const auto& item:all)require(display.find(item.model)!=Text::npos,"dialogue table");
        for(bool phone:{false,true}){
            auto chart=dialogue::chart(all,ru,phone);
            require(chart.find("<title>")!=Text::npos && chart.find("T=0")!=Text::npos,"unlabelled figure");
            for(const auto& item:all)require(chart.find(item.model)!=Text::npos,"missing dialogue row");
        }
    }
});}
