#include "transfers.hpp"
using namespace st;
int main(){return command([]{
    auto data=json(root()/"experiments/strix-control/runs.json");
    for(bool ru:{false,true}) {
        auto [body,chart]=transfers(data,ru);
        require(chart.find(ru?"+37,43%":"+37.43%")!=Text::npos&&chart.find(ru?"-17,75%":"-17.75%")!=Text::npos,
                "wrong plotted speedup");
        require(body.find(ru?"4 КиБ | 128,45 | 80,37 | +37,43% | 3/4":"4 KiB | 128.45 | 80.37 | +37.43% | 3/4")!=Text::npos,
                "unexpected direct result");
        require(body.find(ru?"-17,75% | 2/4":"-17.75% | 2/4")!=Text::npos,"missing regression");
        require(std::count(body.begin(),body.end(),'\n')==11,"expected all nine sizes");
    }
    auto reject=[&](auto change){
        auto bad=data;
        change(bad);
        try{(void)transfer_table(bad,false);}catch(const std::exception&){return;}
        fail("accepted a damaged experiment");
    };
    reject([](auto& v){v["runs"].erase(1);});
    reject([](auto& v){v["bytes"][0]=4;});
    reject([](auto& v){v["warmups"]=0;});
    reject([](auto& v){v["repetitions"]=241;});
    reject([](auto& v){v["runs"][2]["path"]="host";});
    reject([](auto& v){v["runs"][0]["p50"][1]=0;});
    reject([](auto& v){v["runs"][6]["p50"][3]=true;});
    reject([](auto& v){v["runs"][7]["p90"][8]=1;});
    reject([](auto& v){v["runs"][0]["p90"].erase(0);});
    reject([](auto& v){v["extra"]="unknown";});
    for(auto& run:data["runs"]){run["p50"][0]=2;run["p90"][0]=2;}
    require(transfer_table(data,false).find("64 B | 2.00 | 2.00 | 0.00% | 0/4")!=Text::npos,"tie counted as a win");
});}
