// SPDX-License-Identifier: MIT
#include "../../experiments/paired-rows/row_trace.hpp"
using namespace st;
int main(){return command([]{
    unsigned refused=0;
    for(unsigned part:{3,5,7})for(Text mode:{"local","audit","shared"}){
        auto log=[&](unsigned i){
            Text id=std::to_string(i);
            Text s="event=tp_paired rank="+id+" transport=tcp\n"
                   "event=tp_communicator rank="+id+" windows=device\n";
            if(mode!="local")s+="STRIX_QROWS "+id+" "+std::to_string(part)+" "+
                    std::to_string(mode=="audit")+" 144 "+std::to_string(144*((part+1)/2))+" "+
                    std::to_string(16986931200ULL/8*part)+" 16986931200\n";
            return s+"event=load_completed kind=text elapsed_ms="+(i?"8755":"8522")+" source=excluded\n";
        };
        auto a=log(0),b=log(1);
        auto counters=row_trace::compare(mode,a,b,part);
        require(counters.at("load_ms")==8755 && counters.at("eighths")==(mode=="local"?0U:part) &&
                counters.dump().find("excluded")==Text::npos,"failed Q2 trace projection");
        auto bad=[&](Text s){
            rejects([&]{(void)row_trace::compare(mode,s,b,part);});++refused;
        };
        bad(a+a);bad(b);bad("");bad(a+"STRIX_QROWS ");bad(a+"differs from local upload");
        bad(a+"incomplete shared Qwen weights");bad(a+Text(1,'\0'));bad(a+"STRIX_SLICED ");
        if(mode=="local")continue;
        for(Text key:{" 144 "," 16986931200\n","STRIX_QROWS ","windows=device"}){
            auto changed=a;changed.replace(a.find(key),key.size()," 0 ");
            bad(changed);
        }
        rejects([&]{(void)row_trace::compare(mode,a,b,part==3?7:3);});++refused;
    }
    require(refused==102,"negative test count");
});}
