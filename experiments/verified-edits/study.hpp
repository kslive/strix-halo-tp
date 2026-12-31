// SPDX-License-Identifier: MIT
#pragma once
#include "common.hpp"
#include <map>
#include <set>

// A hit is an accepted proposal from the verifier. Time to first
// token and answer throughput come from the client stream, not the
// server's internal forward-pass counter.
namespace st::edits {
struct EditRow{
    Text task;
    bool passed=false,exact=false,unchanged=false;
    u64 loops=0,invalid=0,wall=0,n=0,first=0,last=0;
    u64 hit=0,offered=0,regions=0,accepted=0,proposed=0;
    std::vector<std::pair<u64,u64>> spans;
    double rate()const{
        if(n<2||last<=first)return 0;
        return static_cast<double>(n-1)*1e6/static_cast<double>(last-first);
    }
};
struct Run{
    Text mode;
    u64 seed=0,total=0,passed=0,exact=0,turns=0,lost=0,recovered=0,loops=0,invalid=0;
    std::vector<EditRow> rows;
};
inline Text hash_id(const Json& value){
    auto id=str(value);
    require(id.size()==64&&id.find_first_not_of("0123456789abcdef")==Text::npos,"invalid digest");
    return id;
}
inline std::vector<Run> study(const Json& runs){
    const Words names{"G_module","G_segment","G_route","S_module","O_route","L_segment"};
    std::vector<Run> out;
    std::map<Text,Json> metadata;
    std::set<Text> receipts;
    require(runs.is_array()&&runs.size()>=2&&runs.size()<=16,"invalid run count");
    for(const auto& record:runs){
        auto& current=out.emplace_back();
        current.mode=str(record.at("mode"));
        current.seed=count(record.at("seed"));
        const auto& tests=record.at("tests");
        require(record.is_object()&&record.size()==3&&current.seed==out.front().seed&&
            tests.is_array()&&tests.size()==names.size()&&current.seed<=(1ULL<<31)-1,"inconsistent edits suite");
        require(one_of(current.mode,{"dflash","original","lookup","remap","remap-audit","growing","growing-audit","sampled","sampled-audit"})&&
            out.front().mode=="dflash","missing DFlash reference");
        require(receipts.insert(tests.dump()).second,"duplicate run");
        for(size_t i=0;i<names.size();++i){
            const auto& task=tests.at(i);
            const auto& ref=runs.at(0).at("tests").at(i);
            const auto& turns=task.at("turns");
            const auto& base=ref.at("turns");
            const bool routed=i==2||i==4;
            auto& row=current.rows.emplace_back();
            row.task=str(task.at("task"));
            row.passed=task.at("passed").get<bool>();
            row.wall=count(task.at("wall_us"));
            row.loops=count(task.at("loops"));
            row.invalid=count(task.at("invalid"));
            require(task.is_object()&&task.size()==6&&row.task==names[i]&&row.wall>0&&
                row.wall<7200000000ULL&&row.loops<=3&&row.invalid<=2,"task metadata");
            require(turns.is_array()&&!turns.empty()&&turns.size()<=(routed?5U:1U)&&
                (!routed||!row.passed||turns.size()>=2),"bad edit turns");
            current.turns+=turns.size();
            u64 elapsed=0;
            row.exact=row.unchanged=turns.size()==base.size();
            for(size_t j=0;j<turns.size();++j){
                const auto& turn=turns.at(j);
                const auto input=hash_id(turn.at("request")),answer=hash_id(turn.at("response"));
                const auto n=count(turn.at("nt")),p=count(turn.at("prompt"));
                const auto f=count(turn.at("first_us")),l=count(turn.at("last_us")),w=count(turn.at("wall_us"));
                const auto pre=count(turn.at("prefill_us")),dec=count(turn.at("decode_us"));
                require(turn.is_object()&&turn.size()==15&&n<=3072&&n>0&&p>0&&p+n<=32768&&
                    f>0&&f<=l&&l<=w&&w<=row.wall&&pre<7200000000ULL&&dec<7200000000ULL,
                    "invalid timing or length");
                const Json signature{n};
                auto [it,inserted]=metadata.emplace(answer,signature);
                require(inserted||it->second==signature,"conflicting answer");
                const auto a=count(turn.at("accepted")),b=count(turn.at("proposed"));
                const auto h=count(turn.at("from_input")),q=count(turn.at("offered")),s=count(turn.at("regions"));
                require(s<=q&&h<=q&&q<=b&&h<=a&&a<=n&&a-h<=b-q&&b-q<=3*(n+1)&&
                    s<=n+1&&q<=(current.mode.starts_with("sampled")?1023:current.mode.starts_with("growing")?767:96)*s,"impossible proposal totals");
                const auto& spans=turn.at("spans");
                require(spans.is_array(),"expected span counters");
                if(current.mode.ends_with("-audit")){
                    require(spans.size()==s,"missing span");
                    u64 offered=0,hit=0;
                    const bool fixed=current.mode=="remap-audit";
                    const bool sampled=current.mode=="sampled-audit";
                    u64 limit=fixed?96:63;
                    for(const auto& item:spans){
                        require(item.is_array()&&item.size()==2,"span format");
                        const auto proposed=count(item.at(0)),matched=count(item.at(1));
                        require(proposed>=8&&proposed<=limit&&matched<=proposed,"span length");
                        offered+=proposed;
                        hit+=matched;
                        row.spans.emplace_back(proposed,matched);
                        if(!fixed){
                            if(proposed!=matched)limit=63;
                            else if(proposed==limit)limit=sampled?1023:(limit==63?255:767);
                        }
                    }
                    require(offered==q&&hit==h,"span totals");
                }else require(spans.empty(),"unexpected trace");
                if(current.mode=="original")require(b==0,"original ran a drafter");
                if(current.mode=="dflash")require(q==0,"reference used lookup");
                if(current.mode=="lookup")require(q<=4*s,"lookup horizon");
                if(current.mode.starts_with("sampled"))require(q>=8*s,"undersized proposal");
                if(current.mode.starts_with("remap")||current.mode.starts_with("growing")){
                    require(q>=8*s&&(!q||row.task.starts_with("G_")),"unexpected edit proposals");
                }
                if(!j){
                    require(input==hash_id(base.at(0).at("request"))&&p==count(base.at(0).at("prompt")),"different initial question");
                    row.n=n;row.first=f;row.last=l;
                }
                if(j<base.size()){
                    row.unchanged&=hash_id(base.at(j).at("request"))==input;
                    row.exact&=hash_id(base.at(j).at("response"))==answer;
                }
                row.hit+=h;row.offered+=q;row.regions+=s;
                row.accepted+=a;row.proposed+=b;
                elapsed+=w;
            }
            require((elapsed>row.wall?elapsed-row.wall:row.wall-elapsed)<=turns.size(),"task duration mismatch");
            row.exact&=row.unchanged;
            const auto ok=ref.at("passed").get<bool>();
            if(row.exact)require(ok==row.passed&&row.invalid==count(ref.at("invalid"))&&
                    row.loops==count(ref.at("loops")),"conflicting scores");
            current.lost+=ok&&!row.passed;
            current.recovered+=!ok&&row.passed;
            current.total+=row.wall;
            current.exact+=row.exact;
            current.passed+=row.passed;
            current.loops+=row.loops;
            current.invalid+=row.invalid;
        }
    }
    return out;
}
}
