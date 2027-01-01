// SPDX-License-Identifier: MIT
#include "../../experiments/paired-rows/mix_report.hpp"
#include "../../experiments/paired-rows/mix_trace.hpp"

using namespace st;
namespace {
Text sample(const mixed::Result& item,unsigned rank,View mode){
    const auto& r=item.launches;
    Text id=std::to_string(rank);
    Text s="event=tp_paired rank="+id+"\nevent=tp_communicator rank="+id+
           " windows=device\nevent=load_completed kind=text elapsed_ms=12000\n";
    bool wide=item.alias=="qwen-quality-pair" || item.alias=="qwen-fast-pair";
    if(one_of(item.prior,{"sample","slice"}) && (mode=="local" || item.method!="both")){
        s+=wide?"STRIX_SLICED 49152 45508198400 22955425792 0\n":
                "STRIX_SLICED 20480 13153337344 6576668672 0\n";
    }
    if(mode!="local"){
        const unsigned n=(wide?48:40)*(item.method=="both"?3:1);
        s+="STRIX_QROWS "+id+" "+std::to_string(r.share)+" "+(mode=="audit"?"1":"0")+" "+
          std::to_string(n)+" "+std::to_string(r.messages)+" "+std::to_string(r.bytes)+
          " "+std::to_string(r.bytes*8/r.share)+"\n";
    }
    return s;
}
}
int main(){
    return command([]{
        const auto runs=mixed::studies();
        require(!runs.empty(),"empty read report");
        for(auto& run:runs){
            for(auto mode:{"local","audit","shared"}){
                auto a=sample(run,0,mode),b=sample(run,1,mode);
                auto d=mixed::trace(run,mode,a,b);
                require(d.at("load_ms")==12000,"inconsistent timers");
                rejects([&]{mixed::trace(run,mode,a,a);});
                rejects([&]{mixed::trace(run,mode,a,b+b);});
                rejects([&]{mixed::trace(run,mode,b,a);});
                rejects([&]{mixed::trace(run,mode,a,b+"model upload failed\n");});
                rejects([&]{mixed::trace(run,mode,a+"STRIX_QROWS 0 7 0 0 0 0 0\n",b);});
                rejects([&]{mixed::trace(run,View(mode)=="audit"?"shared":"audit",a,b);});
            }
            if(run.alias=="qwen-fast-pair")continue;
            const auto part=run.alias=="qwen-quality-pair"?"flash-q4":
                            run.alias=="qwen4-uncensored-pair"?"uncensored":"a3b";
            const auto path=root()/"experiments/paired-rows"/part;
            const auto sizes=json(path.string()+"-sizes.json");
            Json v=json(path.string()+".json");
            auto test=[&]{return mixed::verify(v,sizes,run.alias);};
            require(test().launches.all.n==run.launches.all.n,"inconsistent report");
            for(auto field:{"/schema","/eighths","/diagnostic/trial/checked","/pairs/2/trial/load_ms",
                            "/pairs/0/seed","/pairs/1/trial/counts/2","/pairs/4/trial/read/0",
                            "/requests/0/task","/requests/0/prompt","/requests/2/trial/sha256",
                            "/requests/3/trial/seconds","/requests/1/base/tokens","/pilots/1/order"}){
                auto& item=v.at(Json::json_pointer(field));
                auto old=item;
                item=0;
                rejects(test);
                item=old;
            }
            auto spread=mixed::sensitivity(run.launches);
            require(spread.omit_low>0 && spread.low<=spread.high,"sensitivity check failed");
            for(bool lang:{true,false})require(!mixed::details(run,lang).empty(),"missing read summary");
        }
        for(bool lang:{true,false})for(bool small:{true,false}){
            const auto img=mixed::graph(runs,lang,small);
            for(const auto& item:runs)
                require(img.find(item.model)!=img.npos,"model missing from launch chart");
        }
        std::cout<<runs.size()<<" load profiles verified\n";
    });
}
