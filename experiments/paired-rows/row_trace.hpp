// SPDX-License-Identifier: MIT
#pragma once
#include "../paired-load/load_trace.hpp"
#include "layout.hpp"

// Only return counts. Keep user data, file names and peer addresses local.
namespace st::row_trace {
struct Result {
    u64 load_ms=0,part=0,messages=0,payload=0;
};
inline Result rank(View log,unsigned index,View mode,unsigned fraction){
    using namespace load_trace::detail;
    require(index<2 && (fraction==3 || fraction==5 || fraction==7) &&
            (mode=="local" || mode=="shared" || mode=="audit"),"invalid row trace options");
    require(!log.empty() && log.find('\0')==log.npos,"invalid Q2 log");
    for(View error:{"incomplete Qwen weight transfer","incomplete shared Qwen weights",
                    "differs from local upload","model upload failed","STRIX_SLICED","STRIX_RELAY"})
        require(log.find(error)==log.npos,"foreign profile or incomplete Q2 load");
    auto peer=unique_line(log,"event=tp_paired rank=");
    require(digits(peer)==index,"wrong rank in Q2 pair");
    auto link=unique_line(log,"event=tp_communicator rank=");
    require(digits(link)==index,"wrong Q2 communicator rank");
    unsigned matches=0;
    while(!trim(link).empty())matches+=word(link)=="windows=device";
    require(matches==1,"expected one device window mode");
    auto timer=unique_line(log,"event=load_completed kind=text elapsed_ms=");
    Result row;
    row.load_ms=integer(word(timer),600000);
    require(row.load_ms>0,"invalid Q2 loader time");
    if(mode=="local"){
        require(log.find("STRIX_QROWS")==log.npos,"unexpected paired reader");
        return row;
    }
    const auto position=log.find("STRIX_QROWS");
    require(position!=log.npos && (!position || log[position-1]=='\n') &&
            log.find("STRIX_QROWS",position+1)==log.npos,"invalid transfer line");
    auto line=unique_line(log,"STRIX_QROWS ");
    require(digits(line)==index && digits(line)==fraction && digits(line)==(mode=="audit") &&
            digits(line)==144,"wrong Q2 transfer plan or role");
    row.part=fraction;
    row.messages=digits(line);
    row.payload=digits(line);
    require(row.messages==144*((fraction+1)/2) && row.payload==16986931200ULL/8*fraction &&
            digits(line)==16986931200ULL && trim(line).empty(),"unexpected Q2 transfer volume");
    return row;
}
inline Json compare(View mode, View a, View b,unsigned fraction=strix_qrows::kEighths){
    const auto x=rank(a,0,mode,fraction);
    const auto y=rank(b,1,mode,fraction);
    require(x.messages==y.messages && x.payload==y.payload && x.part==y.part,"inconsistent transfer");
    return {{"mode",Text(mode)},{"eighths",x.part},{"messages",x.messages},{"payload",x.payload},
            {"verified_per_rank",mode=="audit"?x.payload:0ULL},{"load_ms",std::max(x.load_ms,y.load_ms)}};
}
} // namespace st::row_trace
