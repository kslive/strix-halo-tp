// SPDX-License-Identifier: MIT
#include "transfer_load.hpp"
#include "../../experiments/paired-rows/layout.hpp"

namespace st::relay {
namespace {
using namespace qrows_proof;
constexpr auto fraction = strix_qrows::kEighths;
static_assert(!strix_qrows::kCheck);
static_assert(fraction==3 || fraction==5 || fraction==7);
Counts inventory(){
    std::vector<Shape> shapes;
    const auto list=json(root()/"experiments/paired-rows/sizes.json");
    require(list.is_array() && list.size()==3,"expected three Q2 expert matrix layouts");
    for(const auto& item:list){
        const auto& d=item.at(0);
        require(item.is_array() && item.size()==2 && d.is_array() && d.size()==4,
                "invalid Qwen tensor descriptor");
        const auto name=str(d.at(0));
        require(name=="down" || name=="gate" || name=="up","unknown Qwen expert matrix");
        auto kind=name=="down"?Shape::down:name=="up"?Shape::up:Shape::gate;
        shapes.push_back({kind,count(d.at(1)),count(d.at(2)),count(d.at(3)),count(item.at(1))});
    }
    auto v=inspect<fraction>(shapes);
    require(v.tensors==144 && v.bytes!=0 && v.total==16986931200ULL,"unexpected Q2 shapes");
    return v;
}
}
Start qwen_start(const Json& d, bool shared, size_t total,size_t ok,bool audit){
    static const auto shape=inventory();
    require(d.size()==7 && count(d.at("correct"))==ok && count(d.at("requests"))==total &&
            ok<=total && (!audit || shared),"invalid Q2 launch");
    Start s;
    s.ready=real(d.at("ready"));
    s.load=.001*count(d.at("load_ms"));
    require(s.load>0 && s.ready<600 && s.ready+.16>=s.load &&
            std::abs(s.ready*10-std::round(s.ready*10))<1e-8,"invalid readiness or load timer");
    const auto counts=shared? Json::array({shape.tensors,shape.messages,shape.bytes,shape.total})
                            : Json::array({0,0,0,0});
    require(d.at("counts")==counts && count(d.at("checked"))==(audit?shape.bytes:0),
            "Q2 payload size or verification mismatch");
    const auto& read=d.at("read");
    require(read.is_array() && read.size()==2,"both readers required");
    for(unsigned i=0;i<2;++i){
        const auto bytes=count(read.at(i));
        const auto local_floor=shape.total-((shared && i==1 && !audit)?shape.bytes:0ULL);
        require(bytes>=local_floor && bytes<(u64{128}<<30),"unexpected Qwen process reads");
        s.gb[i]=bytes*1e-9;
    }
    return s;
}
Report verify_qwen(const Json& v){
    require(v.size()==6 && count(v.at("schema"))==1 && v.at("alias")=="qwen-fast-pair" &&
            count(v.at("eighths"))==fraction,"wrong Q2 reader profile");
    auto r=verify_launches(v,fraction,false,true);
    const auto shape=inventory();
    require(r.bytes==shape.bytes && r.messages==shape.messages,"wrong Q2 packet total");
    size_t load_wins=0,read_wins=0;
    for(const auto& p:r.pairs){
        load_wins+=p.before.load>p.after.load;
        read_wins+=p.before.read()>p.after.read();
    }
    require(r.faster>=6 && load_wins>=6 && read_wins>=6 && r.trial.ready<.92*r.base.ready &&
            r.trial.load<.92*r.base.load && r.trial.read()<.93*r.base.read() &&
            std::abs(r.primary.patch.rate()/r.primary.base.rate()-1.)<.025,
            "Q2 launch or decode guard failed");
    for(View tag:{"AB","BA"}){
        double ready=0,load=0;
        for(const auto& p:r.pairs)if(p.order==tag){
            ready+=p.before.ready-p.after.ready;
            load+=p.before.load-p.after.load;
        }
        require(ready>0 && load>0,"order-specific Q2 regression");
    }
    for(const auto& p:r.pairs)
        require(8*(r.base.ready-r.trial.ready)>p.before.ready-p.after.ready &&
                8*(r.base.load-r.trial.load)>p.before.load-p.after.load,
                "Q2 result depends on a single start");
    return r;
}
} // namespace st::relay
