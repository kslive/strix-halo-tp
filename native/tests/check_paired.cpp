#include "bench.hpp"
using namespace st;
namespace {
Json run(int mode,int round,double speed){
    Json samples=Json::array();
    for(int i=0;i<20;++i)samples.push_back({{"tokens",320},{"task","test_"+std::to_string(std::min(i,19-i))},{"rate",speed},{"seconds",8}});
    return {{"mode",mode},{"round",round},{"speed",std::move(samples)}};
}
Text output(const Json& trials){std::ostringstream s;paired(trials,s);return s.str();}
}
int main(){return command([]{
    auto result=output({run(0,1,21),run(1,1,42),run(1,2,28),run(0,2,42)});
    for(auto line:{"20/20 requests, 10/10 prompt pairs","0/20 requests, 0/10 prompt pairs",
        "leave one prompt out    +100.00% to +100.00%","28.00 to 33.60    +20.00% across 2 matched rounds",
        "wins 10/10 prompts    leave one prompt out    +20.00% to +20.00%"})
        require(result.find(line)!=Text::npos,"paired results");
    auto trial=run(1,1,40);
    for(auto i:{0,19})trial["speed"][i]["rate"]=20;
    require(output({run(0,1,40),trial}).find("leave one prompt out    -10.00% to +0.00%")!=Text::npos,"dominant prompt");
    rejects([]{output({run(0,1,40),run(1,2,40)});});
    rejects([]{output({run(0,1,40),run(0,1,41)});});
    for(auto k:{"tokens","task","rate"}){
        auto bad=trial;bad["speed"][0][k]=0;
        rejects([&]{output({run(0,1,40),bad});});
    }
    auto row=parse_json(R"({"seconds":160,"unaccounted_s":0.01,"power_samples":640,"temperature_samples":320,"max_gap_s":0.5,
        "mean_watts":100,"joules_per_token":2.5,"min_available_gib":12,"peak_gfx_c":80,"peak_tctl_c":85,
        "median_gpu_mhz":2800,"rdma_gib":40,"rx_lost_frames":0})");
    trial["sensors"]=Json::array({row,row});
    std::ostringstream s;telemetry(Json::array({trial}),s);require(s.str().find("5.000 J/token")!=Text::npos,"power");
    for(auto& [key,v]:std::map<Text,double>{{"rdma_gib",43},{"seconds",170},{"power_samples",100},{"joules_per_token",1.5},{"rx_lost_frames",-1}}){
        auto bad=trial;bad["sensors"][0][key]=v;rejects([&]{telemetry(Json::array({bad}),s);});
    }
});}
