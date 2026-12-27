#include "readers.hpp"
using namespace st;
int main(){return command([]{
    auto data=json(root()/"experiments/gufo-cover/long/controls.json");
    for(bool ru:{false,true}){
        auto table=controls_table(data,ru);
        require(table.find(ru?"+0,54% | 13/20":"+0.54% | 13/20")!=Text::npos,"missing A3B comparison");
        require(table.find(ru?"-0,43% | 9/20":"-0.43% | 9/20")!=Text::npos,"missing Uncensored comparison");
        require(table.find("3/4 | 8/24 | 22/24 | 72/72")!=Text::npos,"missing controls");
    }
    auto reject=[&](auto change){
        auto bad=data;
        change(bad.at("qwen4-35b-a3b").at("4"));
        try{(void)controls_table(bad,false);}catch(const std::exception&){return;}
        fail("bad control run accepted");
    };
    reject([](auto& r){r["speed"][0]["tokens"]=319;});
    reject([](auto& r){r["speed"][4]["first"]=500;});
    reject([](auto& r){r["quality"][20]["task"]="warm";});
    reject([](auto& r){r["quality"][0]["pass"]=nullptr;});
    reject([](auto& r){r["smoke"][1]["extra"]=1;});
    reject([](auto& r){r["quality"].erase(30);});
});}
