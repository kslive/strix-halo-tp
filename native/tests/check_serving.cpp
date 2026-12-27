#include "serving.hpp"
using namespace st;
int main(){return command([]{
    auto data=json(root()/"experiments/serving/streams.json");
    auto list=pages::models();
    auto counters=json(root()/"experiments/serving/devices.json");
    auto faulty=counters;faulty[Text(deep)][0]["rdma_rx_lost"][3]=1;
    rejects([&]{serving::hardware(list,faulty,false);});
    faulty=counters;faulty[Text(q4)][1]["gpu_busy_pct"]=102;
    rejects([&]{serving::hardware(list,faulty,false);});
    for(bool ru:{false,true}){
        auto doc=read_file(root()/"experiments/serving"/(ru?"README.ru.md":"README.md"));
        auto report=serving::render(list,data,ru);
        require(doc.find(serving::hardware(list,counters,ru))!=Text::npos,"outdated device table");
        require(report.answers==150&&report.comparisons==70,"incomplete service run");
        require(doc.find(report.speeds)!=Text::npos&&doc.find(report.split)!=Text::npos,"outdated service tables");
    }
    auto bad=[&](auto change){
        auto copy=data;change(copy[Text(deep)]);rejects([&]{serving::render(list,copy,false);});
    };
    bad([](Json& a){a[0]["same"]=true;});
    bad([](Json& a){a[10]["same"]=nullptr;});
    bad([](Json& a){a[12]["rate"]=1;});
    bad([](Json& a){a[5]["reason_chars"]=1;});
    bad([](Json& a){a[12]["prompt"]=10000;});
    bad([](Json& a){a[19]["finish"]="stop";});
    bad([](Json& a){a[3]["visible"]=0;});
    bad([](Json& a){a.erase(a.begin());});
});}
