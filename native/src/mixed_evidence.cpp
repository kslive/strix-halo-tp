// SPDX-License-Identifier: MIT
#include "mixed_evidence.hpp"
#include "../../experiments/paired-rows/mixed_layout.hpp"
#include "../../experiments/verified-drafts/requests.hpp"

namespace st::mixed {
namespace {
using strix_mixed_reads::Matrix;
using strix_mixed_reads::Volume;
using relay::Start;
constexpr View q4="qwen-quality-pair";
constexpr View a3b="qwen4-gufo-pair";
constexpr View uncensored="qwen4-uncensored-pair";
constexpr std::array<unsigned,9> schedule{6853,2719,9747,5138,7743,1235,2479,3593,6714};
Volume inventory(const Json& values,bool large,unsigned fraction,bool narrow){
    require(values.is_array() && values.size()==6,"expected six Qwen weight shapes");
    std::vector<Matrix> layout;
    for(const auto& item:values){
        const auto& d=item.at(0);
        require(item.is_array() && item.size()==2 && d.is_array() && d.size()==4,
                "invalid Qwen tensor descriptor");
        using Kind=Matrix::Kind;
        const auto name=str(d.at(0));
        require(one_of(name,{"down","gate","up"}),"unknown expert matrix");
        auto kind=name=="down"?Kind::down:name=="up"?Kind::up:Kind::gate;
        layout.push_back({kind,count(d.at(1)),count(d.at(2)),count(d.at(3)),count(item.at(1))});
    }
    const auto volume=strix_mixed_reads::counts(layout,large?48U:40U,fraction,narrow);
    require(volume.per_rank>0 && volume.independent+volume.per_rank==
            (large?38508953600ULL:10695475200ULL),"incomplete Qwen inventory");
    return volume;
}
Start start(const Json& d,const Volume& vol,size_t tasks,size_t correct,bool shared,bool audit){
    require(d.size()==7 && count(d.at("correct"))==correct && correct<=tasks &&
            count(d.at("requests"))==tasks,"launch verdict mismatch");
    Start s;
    s.ready=real(d.at("ready"));
    s.load=.001*count(d.at("load_ms"));
    require(s.load>0 && s.ready>=1 && s.ready<600 && s.ready+.16>=s.load &&
            std::abs(s.ready*10-std::round(s.ready*10))<1e-8,"invalid startup timer");
    const std::array<u64,4> expect=shared?
        std::array<u64,4>{vol.tensors,vol.messages,vol.payload,vol.per_rank}:std::array<u64,4>{};
    const auto& receipt=d.at("counts");
    require(receipt.is_array() && receipt.size()==expect.size() &&
            count(d.at("checked"))==((shared && audit)?vol.payload:0ULL),"incorrect verification count");
    for(size_t i=0;i<expect.size();++i)
        require(count(receipt.at(i))==expect[i],"invalid packet or tensor counter");
    const auto& reads=d.at("read");
    require(reads.is_array() && reads.size()==2,"need both process read counts");
    for(unsigned rank=0;rank<2;++rank){
        const auto bytes=count(reads.at(rank));
        const auto local=vol.per_rank+vol.independent-((rank==1 && shared && !audit)?vol.payload:0ULL);
        require(bytes>=local && bytes<(u64{160}<<30),"unexpected process reads");
        s.gb[rank]=bytes*1e-9;
    }
    return s;
}
Words sequence(const fs::path& path,size_t n){
    std::istringstream input(read_file(root()/"experiments"/path));
    Words names;
    for(Text name;input>>name;)names.push_back(name);
    require(names.size()==n+1 && names.front()=="warm" &&
            std::set<Text>(names.begin(),names.end()).size()==names.size(),"changed suite");
    names.erase(names.begin());
    return names;
}
void mean(Start& sum,const Start& value){
    sum.ready+=value.ready/6;
    sum.load+=value.load/6;
    for(unsigned i=0;i<2;++i)sum.gb[i]+=value.gb[i]/6;
}
void check_gains(const relay::Report& r){
    for(auto metric:{0,1,2}){
        auto value=[&](const Start& a){return metric==0?a.ready:metric==1?a.load:a.read();};
        double total=0,biggest=0;
        std::array<double,2> gain{};
        size_t wins=0;
        for(size_t i=0;i<6;++i){
            const auto& p=r.pairs.at(i);
            const auto diff=value(p.before)-value(p.after);
            total+=value(p.before);
            gain[i%2]+=diff;
            biggest=std::max(biggest,diff);
            wins+=diff>0;
        }
        const auto decrease=gain[0]+gain[1];
        require(gain[0]>0 && gain[1]>0 && decrease>biggest &&
                decrease/total>(metric==2?.07:.08) && wins>=5,"launch guard failed");
    }
}
} // namespace

Result verify(const Json& report,const Json& sizes,View alias){
    const bool large=alias==q4;
    require(one_of(alias,{q4,a3b,uncensored}) && report.size()==9 &&
            count(report.at("schema"))==1 && str(report.at("alias"))==alias,"wrong upload profile");
    Result out;
    out.alias=alias;
    out.model=large?"Qwen3.8 Flash Next Q4":alias==a3b?"Qwen4 35B A3B":"Qwen4 35B Uncensored";
    out.prior=str(report.at("prior"));
    out.method=str(report.at("method"));
    const auto fraction=count(report.at("eighths"));
    const bool sliced=one_of(out.prior,{"slice","sample"});
    const bool duplex=fraction==4 && !large && sliced && out.method=="exchange";
    require(duplex || ((fraction==3 || fraction==5 || fraction==7) &&
            one_of(out.method,{"down","both"}) &&
            (sliced || (!large && one_of(out.prior,{"raw","sample-full"})))),"unknown load strategy");
    auto& r=out.launches;
    r.share=unsigned(fraction);
    r.qwen=true;
    const auto v=inventory(sizes,large,r.share,out.method!="both");
    r.messages=v.messages;
    r.bytes=v.payload;
    auto first=sequence("verified-drafts/study.txt",28);
    const auto second=sequence("verified-drafts/mirror.txt",28);
    const auto repeat=sequence("paired-load/rjoin.txt",5);
    require(std::equal(first.rbegin(),first.rend(),second.begin()) &&
            repeat==Words{"ledger","tool","array","calc","en_sky"},"wrong control order");
    if(large){
        auto extra=sequence("verified-drafts/depth.txt",7);
        first.insert(first.end(),extra.begin(),extra.end());
    }
    const auto& pilots=report.at("pilots");
    const auto& pairs=report.at("pairs");
    const auto& requests=report.at("requests");
    require(pilots.is_array() && pilots.size()==2 && pairs.is_array() && pairs.size()==6 &&
            requests.is_array() && requests.size()==(large?83:76),"missing launch or request");
    Suite suite;
    size_t index=0;
    for(size_t i=0;i<schedule.size();++i){
        const auto& p=!i?report.at("diagnostic"):i<3?pilots.at(i-1):pairs.at(i-3);
        const auto order=(i<3?i:i-3)%2?"BA":"AB";
        const auto seed=schedule[i];
        require(p.size()==4 && count(p.at("seed"))==seed && str(p.at("order"))==order,
                "wrong launch direction or seed");
        const auto& tasks=i==3?first:i==4?second:repeat;
        size_t ok=0;
        if(i<3)ok=count(p.at("base").at("correct"));
        else for(size_t j=0;j<tasks.size();++j){
            const auto& task=tasks[j];
            const auto test=fixed_task(suite,out.alias,"qwen",task,seed);
            const auto& body=test.spec.at("body");
            const auto& z=requests.at(index++);
            require(z.size()==6 && count(z.at("pair"))==i-2 && str(z.at("task"))==task &&
                    count(z.at("prompt"))>0 && str(z.at("request"))==sha256(body.dump()),
                    "changed input for "+task);
            const auto& a=z.at("base");
            const auto& b=z.at("trial");
            drafts::verify_pair(a,b,count(body.at("max_tokens")),task);
            ok+=a.at("ok").get<bool>();
            r.all.append(a,b);
            if(i<=4){
                out.long_runs.append(a,b);
                if(j<28)r.primary.append(a,b);
            }
        }
        auto before=start(p.at("base"),v,tasks.size(),ok,false,false);
        auto after=start(p.at("trial"),v,tasks.size(),ok,true,!i);
        if(i<3)continue;
        r.pairs.push_back({order,seed,before,after,tasks.size(),ok});
        mean(r.base,before);
        mean(r.trial,after);
        r.faster+=after.ready<before.ready;
        out.load_wins+=after.load<before.load;
        out.read_wins+=after.read()<before.read();
    }
    require(r.primary.n==56 && r.all.n==requests.size() && out.long_runs.n==(large?63:56) &&
            std::abs(r.primary.patch.rate()/r.primary.base.rate()-1.)<.025 &&
            out.long_runs.saved()>-2.5,"post-start guard failed");
    check_gains(r);
    return out;
}

relay::Spread sensitivity(const relay::Report& r){
    // Within each order, exhaust all 3^3 selections with replacement.
    require(r.pairs.size()==6,"three observations per order required");
    long a=0,b=0;
    std::array<long,6> first{},second{};
    for(size_t i=0;i<6;++i){
        const auto& p=r.pairs.at(i);
        require(p.order==(i%2?"BA":"AB") && p.before.ready>=1 && p.before.ready<600 &&
                p.after.ready>=1 && p.after.ready<600,"invalid startup observations");
        a+=first[i]=std::lround(10*p.before.ready);
        b+=second[i]=std::lround(10*p.after.ready);
    }
    auto saved=[](long x,long y){return 100.*(x-y)/x;};
    std::array<double,6> omit;
    for(size_t i=0;i<6;++i)omit[i]=saved(a-first[i],b-second[i]);
    std::array<double,729> draws;
    for(size_t d=0;d<draws.size();++d){
        auto code=d;
        long x=0,y=0;
        for(size_t i=0;i<6;++i){
            const auto j=i%2+2*(code%3);
            code/=3;
            x+=first[j];
            y+=second[j];
        }
        draws[d]=saved(x,y);
    }
    std::sort(draws.begin(),draws.end());
    auto [lo,hi]=std::minmax_element(omit.begin(),omit.end());
    return {draws[18],draws[710],*lo,*hi};
}
} // namespace st::mixed
