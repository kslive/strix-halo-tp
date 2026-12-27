// Compare each mode only to the baseline from the same round. Two directions per task.
#include "bench.hpp"
namespace st {
namespace {
Text pct(double a,double b){
    require(b>0,"invalid interval");double change=100*(a/b-1);
    if(std::abs(change)<.00001)change=0;
    return (change<0?"":"+")+fixed(change,2)+"%";
}
struct Intervals{
    double a=0,b=0;
    void append(double x,double y){a+=x;b+=y;}
};
struct Series{
    std::map<Text,Intervals> samples;
    Intervals sum;
    size_t wins=0,rounds=0;
    void append(const Text& task,double a,double b){
        samples[task].append(a,b);sum.append(a,b);
    }
    void summarize(std::ostream& out,bool combined)const{
        require(samples.size()==10,"expected ten distinct tasks");
        size_t tasks=0;double lo=INFINITY,hi=0;
        for(auto& [key,v]:samples){
            tasks+=v.a>v.b;
            require(sum.b>v.b,"insufficient leave-one-out sample");
            auto ratio=(sum.a-v.a)/(sum.b-v.b);lo=std::min(lo,ratio);hi=std::max(hi,ratio);
        }
        if(combined){
            double tokens=rounds*20*319;
            out<<" combined    "<<fixed(tokens/sum.a,2)<<" to "<<fixed(tokens/sum.b,2)<<"    "<<pct(sum.a,sum.b)
               <<" across "<<rounds<<" matched rounds\n    combined    wins "<<tasks<<"/10 prompts    ";
        }else{
            out<<"    "<<pct(sum.a,sum.b)<<"    wins "<<wins<<"/20 requests, "<<tasks<<"/10 prompt pairs\n    ";
        }
        out<<"leave one prompt out    "<<pct(lo,1)<<" to "<<pct(hi,1)<<'\n';
    }
};
void quality(const Json& a,const Json& b,std::ostream& out){
    Words lost,gained;
    for(auto g:{"smoke","quality"}){
        auto& x=a.at(g);auto& y=b.at(g);
        require(x.is_array()&&y.is_array()&&x.size()==y.size(),"missing paired checks");
        for(size_t i=0;i<x.size();++i){
            auto key=str(x[i].at("task"));require(key==str(y[i].at("task")),"unpaired checks");
            auto old=x[i].at("passed").get<bool>(),now=y[i].at("passed").get<bool>();
            if(old!=now)(old?lost:gained).push_back(key);
        }
    }
    out<<"    lost "<<Json(lost).dump()<<"\n    gained "<<Json(gained).dump()<<'\n';
}
}
void paired(const Json& trials,std::ostream& out){
    require(trials.is_array()&&!trials.empty(),"missing trials");
    std::map<u64,const Json*> controls;
    std::set<std::pair<u64,u64>> seen;
    std::map<u64,Series> all;
    for(auto& run:trials){
        auto round=count(run.at("round")),mode=count(run.at("mode"));
        require(seen.emplace(round,mode).second,"duplicate mode in round");
        if(!mode)controls.emplace(round,&run);
    }
    for(auto& run:trials){
        auto round=count(run.at("round")),mode=count(run.at("mode"));
        require(controls.contains(round),"missing matched control");
        if(!mode)continue;
        auto& ref=*controls.at(round);
        auto& x=ref.at("speed");auto& y=run.at("speed");
        require(x.is_array()&&y.is_array()&&x.size()==20&&y.size()==20,"expected 20 requests");
        auto& group=all[mode];++group.rounds;
        Series now;
        for(size_t i=0;i<20;++i){
            auto key=str(x[i].at("task"));
            require(key==str(y[i].at("task"))&&key==str(x[19-i].at("task"))&&count(x[i].at("tokens"))==320&&
                count(y[i].at("tokens"))==320,"matching prompts and lengths");
            auto a=real(x[i].at("rate")),b=real(y[i].at("rate"));require(a>0&&b>0,"nonpositive rate");
            now.wins+=b>a;now.append(key,319./a,319./b);group.append(key,319./a,319./b);
        }
        out<<"mode "<<mode<<" round "<<round;now.summarize(out,false);
        if(run.contains("quality"))quality(ref,run,out);
    }
    for(auto& [mode,series]:all)if(series.rounds>1){
        out<<"mode "<<mode;series.summarize(out,true);
    }
}
void telemetry(const Json& trials,std::ostream& out){
    for(auto& run:trials){
        double duration=0,power=0;u64 tokens=0,lost=0;
        for(auto& s:run.at("speed")){duration+=real(s.at("seconds"));tokens=add(tokens,count(s.at("tokens")));}
        auto& stations=run.at("sensors");
        require(tokens==6400&&duration>0&&stations.is_array()&&stations.size()==2,"telemetry shape");
        for(auto& row:stations){
            auto v=[&](View key){return real(row.at(key));};
            auto bounded=[&](View key,double min,double max){auto x=v(key);require(x>min&&x<max,"sensor out of range");};
            require(std::abs(v("seconds")-duration)<.002,"speed interval mismatch");
            bounded("unaccounted_s",-.15,.45);bounded("max_gap_s",0,1.6);
            auto watts=v("mean_watts");bounded("mean_watts",0,225);bounded("min_available_gib",0,130);
            bounded("peak_gfx_c",0,130);bounded("peak_tctl_c",0,130);
            require(v("power_samples")>=2.8*duration&&v("power_samples")<=5.5*duration&&
                    v("temperature_samples")>=1.5*duration&&v("temperature_samples")<=2.5*duration,"sensor cadence");
            require(v("median_gpu_mhz")>0&&v("median_gpu_mhz")<=4000&&v("rdma_gib")>0,"missing frequency or traffic");
            require(std::abs(v("joules_per_token")-watts*duration/tokens)<.00015,"energy mismatch");
            lost=add(lost,count(row.at("rx_lost_frames")));power+=watts;
        }
        auto left=real(stations[0].at("rdma_gib")),right=real(stations[1].at("rdma_gib"));
        require(std::abs(left-right)<std::max(1.5,.03*left),"endpoint traffic mismatch");
        out<<"mode "<<run.at("mode")<<" round "<<run.at("round")<<"    "<<fixed(power,2)<<" W combined    "
           <<fixed(power*duration/tokens,3)<<" J/token    RDMA "<<fixed(left,2)<<"/"<<fixed(right,2)<<" GiB    RX lost "<<lost<<'\n';
    }
}
}
