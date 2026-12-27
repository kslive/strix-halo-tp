#include "ds_pair.hpp"
using namespace st;
int main(){return command([]{
    const auto dir=root()/"experiments/deepseek-pair";
    auto data=json(dir/"throughput.json"),profile=json(dir/"phases.json");
    for(bool ru:{false,true}){
        auto report=pages::pair_report(data,profile,ru);
        require(report.answers==210,"expected 210 measured answers");
        const auto doc=read_file(dir/(ru?"README.ru.md":"README.md"));
        for(auto* section:{&report.transfer,&report.width,&report.second,&report.current,&report.clocks})
            require(doc.find(*section)!=Text::npos,"outdated pair table");
        auto stem=ru?"ds-cycle-ru":"ds-cycle";
        auto asset=pages::current_asset(doc,stem);
        require(asset==pages::fingerprint(stem,report.chart)&&read_file(root()/asset)==report.chart,
                "outdated cycle chart");
        require(report.chart.find(ru?"Время проверки DeepSeek":"DeepSeek verification time")!=Text::npos&&
                report.chart.find(ru?"Эксперты":"Experts")!=Text::npos,"wrong chart language");
        require(report.chart.find("131")!=Text::npos&&report.chart.find("B</text>")!=Text::npos,
                "missing sample size");
        require(report.clocks.find(ru?"54,93":"54.93")!=Text::npos&&
                report.clocks.find(ru?"57,00":"57.00")!=Text::npos,"invalid mean cycle time");
        require(report.width.find(ru?"-13,88%":"-13.88%")!=Text::npos,"fixed width comparison");
        require(report.current.find(ru?"42,90":"42.90")!=Text::npos,"pooled deployment rate");
    }
    auto bad_stream=[&](auto change){
        auto other=data;change(other);
        rejects([&]{pages::pair_report(other,profile,false);});
    };
    bad_stream([](auto& t){t["tasks"][2]="extra";});
    bad_stream([](auto& t){t["batches"][0]["times"][0][1]=0;});
    bad_stream([](auto& t){t["batches"][2]["matched"]=9;});
    bad_stream([](auto& t){t["batches"][0]["label"]="fast";});
    bad_stream([](auto& t){t["batches"].erase(1);});
    bad_stream([](auto& t){t["batches"][0]["times"][0].push_back(1);});
    auto bad_profile=[&](auto change){
        auto other=profile;change(other);
        rejects([&]{pages::pair_report(data,other,false);});
    };
    bad_profile([](auto& t){t["samples"][0]["gpu_ms"][1].erase(1);});
    bad_profile([](auto& t){t["samples"][0]["host_ms"][0][0]=-1;});
    bad_profile([](auto& t){t["samples"][0]["marks"]=3;});
    bad_profile([](auto& t){t["samples"][0]["rows"]=0;});
    bad_profile([](auto& t){t["samples"].erase(4);});
    bad_profile([](auto& t){t["labels"][5]="gate";});
});}
