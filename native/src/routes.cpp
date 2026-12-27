// Compare paired decode times. The independent resampling unit is a prompt,
// with both orders of execution kept together, even across repeated blocks.
#include "routes.hpp"
#include "bench.hpp"
namespace st::routes {
namespace {
using Times=std::array<double,2>;
using Clusters=std::array<Times,10>;
void check(const Json& row,View task,View route,size_t block,size_t pass){
    require(getstr(row,"task")==task&&getstr(row,"route")==route&&
            count(row.at("block"))==block+1&&count(row.at("pass"))==pass+1,"unexpected request order");
    require(row.at("matched")==true&&row.at("valid")==true&&getstr(row,"finish")=="length"&&
            count(row.at("tokens"))==320&&count(row.at("reason_chars"))==0&&count(row.at("calls"))==0&&
            count(row.at("chars"))&&count(row.at("prompt"))&&count(row.at("deltas")),"incomplete pair");
    auto bytes=count(row.at("bytes")),chunks=count(row.at("chunks"));
    require(chunks>0&&chunks<=65536&&bytes>=chunks&&bytes<=(16u<<20),"invalid capture size");
    double first=real(row.at("first")),last=real(row.at("last")),rate=real(row.at("rate"));
    require(first>0&&first==real(row.at("visible"))&&last>first&&last<=real(row.at("seconds"))&&
            rate>0&&std::abs(rate-319/(last-first))<1e-6,"invalid response timing");
    if(row.contains("engine_rate"))require(real(row.at("engine_rate"))>0,"invalid backend rate");
}
void uncertainty(Stats& out,const Clusters& groups){
    // Deterministic 32-bit LCG for portable percentile ranks. Ten draws per sample.
    u32 seed=26219;
    std::vector<double> values(50000);
    for(double& x:values){
        double a=0,b=0;
        for(size_t draw=0;draw<groups.size();++draw){
            seed=1664525u*seed+1013904223u;
            auto [c,d]=groups[(u64(seed)*groups.size())>>32];a+=c;b+=d;
        }
        x=100*(a/b-1);
    }
    std::sort(values.begin(),values.end());
    out.lower=values[1249];out.upper=values[48749];
    // Two-sided sensitivity check under exchangeable labels within each prompt.
    auto magnitude=[&](size_t mask){
        double sum=0;
        for(size_t j=0;j<groups.size();++j)
            sum+=(mask&(1u<<j)?-1:1)*(groups[j][0]-groups[j][1]);
        return std::abs(sum);
    };
    double observed=magnitude(0);size_t n=0;
    for(size_t mask=0;mask<1024;++mask)n+=magnitude(mask)+1e-10>=observed;
    out.p=n/1024.0;
}
}
void Sample::append(double duration,double ttft){
    seconds+=duration;first.push_back(1000*ttft);rates.push_back(319/duration);
}
double Sample::pooled()const{return 319*rates.size()/seconds;}
Stats analyze(const Json& data){
    const auto& rows=data.at("rows");
    require(rows.is_array()&&!rows.empty()&&rows.size()%40==0&&rows.size()<=640,"expected complete blocks");
    const auto tasks=keys(Suite{}.prompts.at("fixed"));
    require(tasks.size()==10,"expected ten prompts");
    Stats result;Clusters groups{};
    for(size_t k=0;k<rows.size();k+=2){
        size_t block=k/40,pass=k/20%2,j=k/2%10,i=pass?9-j:j;
        bool swapped=(i+pass+block)%2!=0;
        auto& control=rows[k+swapped];auto& candidate=rows[k+!swapped];
        check(control,tasks[i],"control",block,pass);check(candidate,tasks[i],"candidate",block,pass);
        require(control.at("chars")==candidate.at("chars")&&control.at("prompt")==candidate.at("prompt"),
                "different request or reply lengths");
        auto& part=one_of(tasks[i],{"py_cache","ts_queue","go_pool","rust_csv"})?result.code:result.prose;
        for(size_t side=0;side<2;++side){
            const auto& row=side?candidate:control;
            double first=real(row.at("first")),duration=real(row.at("last"))-first;
            groups[i][side]+=duration;
            for(auto* c:{&part,&result.all})c->samples[side].append(duration,first);
        }
        for(auto* c:{&part,&result.all}){
            double gain=100*(c->samples[1].rates.back()/c->samples[0].rates.back()-1);
            c->changes.push_back(gain);c->wins+=gain>0;
        }
    }
    uncertainty(result,groups);return result;
}
Stats published(){
    auto file=root()/"experiments/stream-languages/router-pair.json";
    auto data=read_file(file,1u<<20);
    require(sha256(data)=="f4f492952f2d7eae9af3cb7f42d1f2cbdb32dc414b21f31e94c4fbe21f0bb5c0","unexpected router dataset");
    return analyze(parse_json(data));
}
void Stats::print(std::ostream& out)const{
    auto show=[&](View label,const Comparison& c){
        out<<label<<" (control, candidate)\n";
        for(auto& row:c.samples)out<<"  median "<<fixed(median(row.rates),4)<<" tok/s, pooled "
            <<fixed(row.pooled(),4)<<" tok/s, median first token "<<fixed(median(row.first),3)<<" ms\n";
        out<<"  candidate faster in "<<c.wins<<"/"<<c.changes.size()<<", median paired change "<<fixed(median(c.changes),4)<<"%\n";
    };
    show("All",all);show("Code",code);show("Prose",prose);
    out<<"Pooled change "<<fixed(100*(all.samples[1].pooled()/all.samples[0].pooled()-1),4)
       <<"%, 95% prompt bootstrap ["<<fixed(lower,4)<<"%, "<<fixed(upper,4)<<"%], sign-flip p="<<fixed(p,4)<<'\n';
}
}
