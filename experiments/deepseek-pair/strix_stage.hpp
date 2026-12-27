#pragma once
#include <array>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <hip/hip_runtime_api.h>
namespace strix_stage {
enum Tag:unsigned { layer_start, qkv, qb, index, attend, oa, ob, router, shared, plan, gate, mid, down, setup, embed, features, final, norm, project, pick, read, tags };
struct Meter {
    using Clock=std::chrono::steady_clock;
    static constexpr unsigned capacity=960;
    std::array<hipEvent_t,capacity> events{};
    std::array<Clock::time_point,capacity> stamps{};
    std::array<unsigned,capacity> labels{};
    unsigned seen[9]{}, count=0, width=0;
    bool active=false, failed=false;
    void stop(){
        if(!failed)std::fputs("ST_CLOCK_ERROR\n",stderr);
        failed=true;
        active=false;
    }
    void mark(Tag step){
        if(!active)return;
        if(count>=capacity){stop();return;}
        if(!events[count]&&hipEventCreate(&events[count])!=hipSuccess){stop();return;}
        labels[count]=step;
        stamps[count]=Clock::now();
        if(hipEventRecord(events[count],nullptr)!=hipSuccess){stop();return;}
        ++count;
    }
    void begin(unsigned rows,bool target){
        active=false;
        if(failed||!target||!rows||rows>8||!std::getenv("STRIX_STAGE_CYCLES"))return;
        auto sample=++seen[rows];
        if(sample>3 && sample%11!=0)return;
        width=rows;count=0;active=true;
        mark(setup);
    }
    void finish(){
        if(!active)return;
        active=false;
        if(count<2||hipEventSynchronize(events[count-1])!=hipSuccess){stop();return;}
        std::array<double,tags> gpu{},cpu{};
        for(unsigned i=1;i<count;++i){
            float ms=0;
            if(hipEventElapsedTime(&ms,events[i-1],events[i])!=hipSuccess){stop();return;}
            gpu[labels[i]]+=ms;
            cpu[labels[i]]+=std::chrono::duration<double,std::milli>(stamps[i]-stamps[i-1]).count();
        }
        char line[1600];int n=std::snprintf(line,sizeof(line),"ST_CLOCK %u %u",width,count);
        for(auto* row:{&gpu,&cpu})for(double v:*row){
            if(n<0||std::size_t(n)+32>=sizeof(line)){stop();return;}
            int m=std::snprintf(line+n,32," %.4f",v);if(m<0||m>=32){stop();return;}
            n+=m;
        }
        std::fprintf(stderr,"%s\n",line);
    }
    ~Meter(){ for(auto e:events) if(e)(void)hipEventDestroy(e); }
};
inline thread_local Meter clock;
struct Reset {~Reset(){clock.active=false;}};
}
