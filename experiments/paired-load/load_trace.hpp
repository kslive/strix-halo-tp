// SPDX-License-Identifier: MIT
#pragma once
#include "common.hpp"
#include "shared_rows.hpp"

// Only export these counters. Model file paths, link addresses, requests and
// payloads can be present in engine logs and must not enter the output.
namespace st::load_trace {
namespace detail {
struct Timeline {
    u64 load=0,upload=0,bytes=0,messages=0,draft=0;
};
inline View word(View& line){
    line=trim(line," \t\r");
    require(!line.empty(),"missing field in launch event");
    const auto value=line.substr(0,line.find_first_of(" \t\r"));
    line.remove_prefix(value.size());
    return value;
}
inline u64 digits(View& rest){
    return integer(word(rest));
}
inline View unique_line(View log,View tag){
    const auto pos=log.find(tag);
    require(pos!=log.npos && log.find(tag,pos+tag.size())==log.npos,
            "need one event per rank for "+Text(tag));
    auto line=log.substr(pos+tag.size());
    return trim(line.substr(0,line.find('\n'))," \t\r");
}
inline u64 upload_time(View log){
    auto line=unique_line(log,"ROCm startup model cache prepared ");
    constexpr View size="92.90 GiB of tensor spans in ";
    require(line.starts_with(size) && line.ends_with("s"),"unexpected model cache");
    line.remove_prefix(size.size());
    line.remove_suffix(1);
    auto dot=line.find('.');
    require(dot!=line.npos && line.size()-dot==4,"invalid upload timer");
    auto seconds=integer(line.substr(0,dot),86400);
    return seconds*1000+integer(line.substr(dot+1),999);
}
inline Timeline inspect(View log,unsigned rank,View mode){
    require(!log.empty() && log.find('\0')==log.npos && log.find("model upload failed")==log.npos &&
            log.find("differs from local upload")==log.npos,"incomplete model load");
    auto code=std::to_string(rank);
    auto peer=unique_line(log,"event=tp_paired rank=");
    require(word(peer)==code && word(peer)=="transport=rdma","expected paired RDMA rank");
    auto comm=unique_line(log,"event=tp_communicator rank=");
    require(word(comm)==code,"wrong rank in communicator");
    unsigned matches=0;
    while(!trim(comm).empty())matches+=word(comm)=="windows=device";
    require(matches==1,"require device windows");
    auto who=unique_line(log,"event=tp_drafter_placement drafter_rank=");
    Timeline m;
    m.draft=integer(word(who),1);
    auto load=unique_line(log,"event=load_completed kind=text elapsed_ms=");
    m.load=integer(word(load),86400000);
    m.upload=upload_time(log);
    require(m.upload>0 && m.upload<=m.load,"upload exceeds total load");

    // Published 1214 checkpoint and TP2 layout. Reject unsupported traces.
    constexpr u64 expert_bytes=191138365440ULL;
    constexpr u64 part=strix_relay::kEighths;
    const bool forwarded=mode!="local",audit=mode=="audit";
    if(forwarded){
        auto r=unique_line(log,"STRIX_RELAY ");
        require(digits(r)==rank && digits(r)==part && digits(r)==u64(audit) &&
                digits(r)==120,"wrong forwarding mode or tensor count");
        m.messages=digits(r);
        m.bytes=digits(r);
        require(m.messages==1190 && m.bytes==(expert_bytes/16)*part &&
                digits(r)==expert_bytes/2 && trim(r).empty(),"incorrect transferred bytes or packets");
    }else{
        require(log.find("STRIX_RELAY")==log.npos,"received shared read log in local mode");
    }
    auto sliced=unique_line(log,"STRIX_SLICED ");
    const auto n=digits(sliced),width=digits(sliced),aligned=digits(sliced),misses=digits(sliced);
    const auto own=8-((forwarded&&!audit)?part:0);
    require(n==5760*own && width==(expert_bytes/8)*own && aligned>=width/2 &&
            aligned<=width/2+2*n*4096 && !misses && trim(sliced).empty(),"slice mismatch or fallback");
    return m;
}
} // namespace detail

inline Json compare(View mode,View first,View second){
    require(one_of(mode,{"local","shared","audit"}),"unknown loader mode");
    auto a=detail::inspect(first,0,mode);
    auto b=detail::inspect(second,1,mode);
    require(a.draft==b.draft && a.bytes==b.bytes && a.messages==b.messages,
            "ranks report different startup plans");
    return Json{{"mode",Text(mode)},{"draft_rank",a.draft},{"forwarded_bytes",a.bytes},
                {"transfers",a.messages},{"upload_ms",Json::array({a.upload,b.upload})},
                {"load_ms",Json::array({a.load,b.load})},{"slower_load_ms",std::max(a.load,b.load)}};
}
} // namespace st::load_trace
