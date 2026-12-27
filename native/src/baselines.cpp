#include "lab.hpp"
namespace st::lab {
void transport(const Json& trials,std::ostream& out){
    constexpr std::array<u64,7> sizes={64,4096,12288,24576,49152,98304,262144};
    const Words modes={"rdma 220 / 0","rdma 10 / 256","rdma 0 / 0","tcp"};
    using Key=std::tuple<Text,u64,u64>;
    std::map<Key,Json> buckets;
    length(trials,8);
    for(size_t i=0;i<8;i++){
        auto& trial=trials.at(i);
        auto& samples=trial.at("trials");
        length(samples,14);
        std::set<std::pair<u64,u64>> seen;
        for(auto& r:samples){
            auto bytes=num(r,"bytes"),gap=num(r,"gap_us");
            require((gap==0||gap==500)&&!num(r,"keepalive_us")&&
                    std::find(sizes.begin(),sizes.end(),bytes)!=sizes.end()&&seen.emplace(bytes,gap).second,
                    "invalid transport size or gap");
            for(Text prefix:{"rtt","exchange"}){
                double p50=number(r,prefix+"_p50_us");
                require(p50>0&&p50<=number(r,prefix+"_p99_us")&&number(r,prefix+"_mean_us")>0,
                        "invalid transport time");
            }
            auto mode=str(r.at("transport"));
            if(mode=="rdma")mode+=" "+std::to_string(num(trial,"spin_us"))+" / "+std::to_string(num(trial,"inline_bytes"));
            require(mode==modes.at(i<4?i:7-i),"transport order");
            buckets[{mode,bytes,gap}].push_back(r);
        }
    }
    out<<"transport     bytes   gap    exchange P50     P99 max    RTT P50    mean exchange (us)\n";
    for(auto& [key,rows]:buckets){
        auto& [mode,bytes,gap]=key;
        length(rows,2);
        auto tail=field(rows,"exchange_p99_us");
        out<<std::left<<std::setw(13)<<mode<<std::right<<std::setw(8)<<bytes<<std::setw(6)<<gap
           <<std::setw(16)<<f(median(field(rows,"exchange_p50_us")))
           <<std::setw(12)<<f(std::max(tail[0],tail[1]))
           <<std::setw(11)<<f(median(field(rows,"rtt_p50_us")))
           <<std::setw(14)<<f(median(field(rows,"exchange_mean_us")))<<'\n';
    }
}

void rebuild(const Json& run,const Json& reference,std::ostream& out){
    Suite suite;
    for(View id:{"smoke","speed","quality"}){
        auto& rows=run.at(id);
        require(labels(rows)==suite.tasks("qwen",id,0)&&flag(rows.at(0),"valid"),"failed warmup or unexpected suite");
    }
    std::vector<Json> before,after;
    for(auto& row:reference.at("rows"))if(num(row,"limit")==320)before.push_back(row);
    auto& speed=run.at("speed");
    require(before.size()==20&&speed.size()==21,"invalid speed count");
    size_t matches=0;
    for(size_t i=0;i<20;i++){
        auto& a=before.at(i);auto& b=speed.at(i+1);
        require(a.at("task")==b.at("task")&&num(a,"prompt")==num(b,"prompt"),"mismatched speed input");
        Sample s(b);s.check(320);
        require(s.first>0&&s.first==number(b,"visible")&&s.last<=number(b,"seconds")&&
                std::abs(319/s.interval()-s.rate)<.002,"bad speed timestamp");
        matches+=num(a,"chars")==num(b,"chars");
        after.push_back(b);
    }
    auto x=summary(before),y=summary(after);
    for(View metric:{"median","pooled","ttft"}){
        double a=number(x,metric),b=number(y,metric);
        out<<metric<<"  "<<f(a,5)<<" -> "<<f(b,5)<<" ("<<(b>=a?"+":"")<<f(gain(a,b))<<"%)\n";
    }
    out<<"Matching character counts "<<matches<<" / 20\n";
    size_t verdicts=0;
    for(size_t k=0;k<2;k++){
        auto& ref=reference.at(k?"thinking":"standard");length(ref,24);
        size_t passed=0;
        for(size_t j=0;j<24;++j){
            bool valid=flag(run.at("quality").at(1+24*k+j),"valid");
            passed+=valid;verdicts+=valid==ref.at(j).get<bool>();
        }
        out<<(k?"Thinking":"Standard")<<" "<<passed<<" / 24\n";
    }
    out<<"Matching verdicts "<<verdicts<<" / 48\n";
    require(verdicts==48&&matches==20,"inconsistent published rebuild");
    for(auto& r:run.at("smoke")){
        auto name=getstr(r,"task");
        require(flag(r,"valid")==(name!="calc"),"unexpected control");
        out<<"  "<<name<<' '<<(flag(r,"valid")?"passed":"missed")<<'\n';
    }
}
}
