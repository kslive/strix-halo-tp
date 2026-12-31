// SPDX-License-Identifier: MIT
#include "../../experiments/paired-load/load_trace.hpp"
using namespace st;
namespace {
Text sample(unsigned rank,View mode){
    const auto id=std::to_string(rank);
    Text s="prefix event=tp_paired rank="+id+" transport=rdma private_data\r\n"
           "prefix event=tp_communicator rank="+id+" path=private_data windows=device extra\n"
           "prefix event=tp_drafter_placement drafter_rank=0 extra\n";
    if(mode!="local"){
        s+="STRIX_RELAY "+id+" 3 "+(mode=="audit"?"1":"0")+" 120 1190 35838443520 95569182720\n";
    }
    s+=mode=="shared"?"STRIX_SLICED 28800 119461478400 59848388608 0\n":
                     "STRIX_SLICED 46080 191138365440 95757533184 0\n";
    return s+"prefix ROCm startup model cache prepared 92.90 GiB of tensor spans in 32.383s\n"
             "prefix event=load_completed kind=text elapsed_ms="+(rank?"38199":"38011")+" ok\n";
}
}
int main(){
    return command([]{
        using load_trace::compare;
        for(View mode:{"local","shared","audit"}){
            auto a=sample(0,mode),b=sample(1,mode);
            const auto report=compare(mode,a,b);
            require(report.at("slower_load_ms")==38199 && report.at("upload_ms").at(1)==32383 &&
                    count(report.at("forwarded_bytes"))==(mode=="local"?0:35838443520ULL) &&
                    report.dump().find("private_data")==Text::npos,"unexpected launch report");
            for(View other:{"local","shared","audit","unknown"})
                if(other!=mode)rejects([&]{(void)compare(other,a,b);});
            rejects([&]{(void)compare(mode,b,a);});
            rejects([&]{(void)compare(mode,a+a,b);});
            rejects([&]{(void)compare(mode,a,"");});
            rejects([&]{(void)compare(mode,a,b+"model upload failed");});
            auto reject=[&](View from,View to){
                auto changed=b;
                auto p=changed.find(from);
                require(p!=Text::npos,"missing trace test field");
                changed.replace(p,from.size(),to);
                rejects([&]{(void)compare(mode,a,changed);});
            };
            reject("windows=device","windows=host");
            reject("transport=rdma","transport=tcp");
            reject("drafter_rank=0","drafter_rank=1");
            reject("92.90","90.92");
            reject("38199","123");
            reject("32.383","32.3");
            reject("32.383","-4.383");
            reject("STRIX_SLICED","absent");
            reject(" 0\nprefix ROCm"," 1\nprefix ROCm");
            if(mode!="local"){
                reject("1190","1191");
                reject("120 ","119 ");
                reject("35838443520","35838443519");
                reject("95569182720","95569182720 additional");
            }
        }
    });
}
