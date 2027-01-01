// SPDX-License-Identifier: MIT
#pragma once
#include "mixed_evidence.hpp"
#include "../paired-load/load_trace.hpp"

namespace st::mixed {
// Inspect only numeric loader receipts. Never export lines of a server log.
inline u64 time_and_counts(const Result& v,View log,unsigned index,View mode){
    using namespace load_trace::detail;
    require(index<2 && one_of(mode,{"local","shared","audit"}) && !log.empty() &&
            log.find('\0')==log.npos,"invalid Qwen log or role");
    for(View error:{"incomplete Qwen weight transfer","incomplete shared Qwen weights",
                    "differs from local upload","model upload failed","STRIX_AUDITED","STRIX_RELAY"})
        require(log.find(error)==log.npos,"foreign profile or failed weight upload");
    auto peer=unique_line(log,"event=tp_paired rank=");
    auto comm=unique_line(log,"event=tp_communicator rank=");
    require(digits(peer)==index && digits(comm)==index,"incorrect tensor parallel rank");
    size_t windows=0;
    while(!trim(comm).empty())windows+=word(comm)=="windows=device";
    require(windows==1,"wrong transfer window");
    auto timer=unique_line(log,"event=load_completed kind=text elapsed_ms=");
    const u64 ms=integer(word(timer),600000);
    require(ms>0,"invalid load time");
    const auto& r=v.launches;
    const auto layers=v.alias=="qwen-quality-pair" || v.alias=="qwen-fast-pair"?48ULL:40ULL;
    const auto first=log.find("STRIX_SLICED");
    if(one_of(v.prior,{"sample","slice"}) && (mode=="local" || v.method!="both")){
        require(first!=log.npos && (!first || log[first-1]=='\n') &&
                log.find("STRIX_SLICED",first+1)==log.npos,"missing or duplicate local reads");
        auto z=unique_line(log,"STRIX_SLICED ");
        const auto n=digits(z),bytes=digits(z),aligned=digits(z),miss=digits(z);
        const auto expected=layers==48?45508198400ULL:13153337344ULL;
        require(n==layers*(layers==48?1024:512) && bytes && bytes%2==0 &&
                bytes==expected && !miss && trim(z).empty() && aligned%4096==0 &&
                aligned>=bytes/2 && aligned<=bytes/2+n*8190 && aligned<bytes,
                "unexpected local read layout");
    }else require(first==log.npos,"unexpected local read mode");
    const auto pos=log.find("STRIX_QROWS");
    if(mode=="local"){
        require(pos==log.npos,"transfer in local run");
    }else{
        require(pos!=log.npos && (!pos || log[pos-1]=='\n') &&
                log.find("STRIX_QROWS",pos+1)==log.npos,"missing or duplicate shared read");
        auto line=unique_line(log,"STRIX_QROWS ");
        require(r.share>0 && r.bytes>0 && r.messages>0 && digits(line)==index &&
                digits(line)==r.share && digits(line)==(mode=="audit") &&
                digits(line)==layers*(v.method=="both"?3:1) && digits(line)==r.messages &&
                digits(line)==r.bytes && digits(line)==r.bytes*8/r.share && trim(line).empty(),
                "invalid Qwen transfer plan");
    }
    return ms;
}
inline Json trace(const Result& r,View mode,View one,View two){
    const auto a=time_and_counts(r,one,0,mode);
    const auto b=time_and_counts(r,two,1,mode);
    const auto& v=r.launches;
    return {{"mode",Text(mode)},{"eighths",mode=="local"?0U:v.share},
            {"messages",mode=="local"?0ULL:v.messages},{"payload",mode=="local"?0ULL:v.bytes},
            {"verified_per_rank",mode=="audit"?v.bytes:0ULL},{"load_ms",std::max(a,b)}};
}
} // namespace st::mixed
