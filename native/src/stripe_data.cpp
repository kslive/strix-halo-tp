// SPDX-License-Identifier: MIT
#include "transfer_load.hpp"
#include "../../experiments/striped-load/stripe.hpp"

namespace st::relay {
namespace {
// Recompute all byte counts from GGUF sizes using the same partition
// function as the loader. Tensors smaller than 2 MiB use ordinary buffered IO.
struct Layout {
    u64 tensors=0,groups=0,packets=0,extent=0,wire=0,whole=0;
    std::array<u64,2> parts{},direct{};
    Layout(){
        using namespace strix_stripes;
        const auto sizes=json(root()/"experiments/striped-load/sizes.json");
        require(sizes.is_array() && sizes.size()==27,"expected GGUF size histogram");
        u64 last=0;
        for(const auto& row:sizes){
            require(row.is_array() && row.size()==2,"size, multiplicity expected");
            const auto bytes=count(row.at(0)),n=count(row.at(1));
            require(bytes>last && bytes<1ULL<<30 && n>0 && n<=512,"invalid size histogram");
            last=bytes;
            constexpr u64 limit=2<<20;
            if(bytes>=limit)whole+=bytes*n;
            if(bytes<threshold){
                if(bytes>=limit)for(auto& part:direct)part+=bytes*n;
                continue;
            }
            tensors+=n;
            extent+=bytes*n;
            u64 at=0;
            require(blocks<packet,main_slots,peer_slots>(bytes,[&](Block b){
                if(!b.count() || b.start!=at || b.count()>bytes-at)return false;
                groups+=n;
                at+=b.count();
                for(int rank:{0,1}){
                    parts[rank]+=n*b.bytes[rank];
                    if(b.bytes[rank]>=limit)direct[rank]+=n*b.bytes[rank];
                }
                std::array<size_t,2> seen{};
                if(!b.send<packet>([&](Block::Link part){
                    if(!part.width || part.width>packet || part.width%16)return false;
                    packets+=n;
                    wire+=part.width*n;
                    for(int rank:{0,1}){
                        if(part.valid[rank]>part.width)return false;
                        seen[rank]+=part.valid[rank];
                    }
                    return true;
                }))return false;
                return seen==b.bytes;
            }) && at==bytes,"incomplete transfer");
        }
        require(tensors==295 && parts[0]+parts[1]==extent && extent==85676015616ULL &&
                whole==87022927872ULL && wire>=std::max(parts[0],parts[1]),"unexpected GGUF layout");
    }
};
}
Start stripe_start(const Json& data, bool split, size_t total,size_t ok,bool audit){
    static const Layout shape;
    const auto& d=data;
    require(d.size()==12 && count(d.at("correct"))==ok && count(d.at("requests"))==total &&
            ok<=total && (!audit || split),"invalid GLM launch");
    Start s;
    s.ready=real(d.at("ready"));
    s.load=.001*count(d.at("load_ms"));
    require(s.load>=10 && s.ready<600 && s.ready+.15>=s.load &&
            std::abs(s.ready*10-std::round(s.ready*10))<1e-8,"invalid readiness or load timer");
    const auto counts=split ? Json::array({shape.tensors,shape.groups,shape.packets,shape.extent})
                            : Json::array({0,0,0,0});
    require(d.at("counts")==counts && count(d.at("wire"))==(split?shape.wire:0) &&
            count(d.at("checked"))==(audit?shape.extent:0) && count(d.at("steady"))>0,
            "mismatched transfer counters");
    for(View key:{"direct","parts","io_us","read"})
        require(d.at(key).is_array() && d.at(key).size()==2,"both ranks required");
    for(unsigned i=0;i<2;++i){
        const auto direct=split?shape.direct[i]:shape.whole;
        require(count(d.at("parts").at(i))==(split?shape.parts[i]:0) &&
                count(d.at("direct").at(i))==direct,"mismatched disk partition");
        const auto read=count(d.at("read").at(i));
        const double seconds=count(d.at("io_us").at(i))*1e-6;
        require(seconds>0 && seconds<=s.ready+.15 && read>=(audit?direct+shape.extent:direct)*.95 &&
                read<(audit?300000000000ULL:direct+10000000000ULL),"inconsistent process counters");
        s.gb[i]=read*1e-9;
    }
    return s;
}
Report verify_stripes(const Json& data){
    using namespace strix_stripes;
    require(!audit && data.size()==6 && count(data.at("schema"))==1 &&
            str(data.at("alias"))=="glm-pair" && data.at("slots")==Json::array({main_slots,peer_slots}),
            "wrong GLM profile or transfer plan");
    return verify_launches(data,0,true);
}
} // namespace st::relay
