#include "ds_pair.hpp"
namespace st::pages {
namespace {
struct Run {
    std::vector<double> rates;
    double code_s{},prose_s{};
    size_t matched{};
    double code() const { return (rates.size()/10)*4*319/code_s; }
    double prose() const { return (rates.size()/10)*6*319/prose_s; }
    double pooled() const { return rates.size()*319/(code_s+prose_s); }
};

std::map<Text,Run> read_runs(const Json& data,size_t& answers){
    const Words names{"loader","dual-off","dual","dual+fast","fast","pin","dual+fast+pin",
                      "policy-0","policy-1","policy-4","policy-2","policy-5","policy-3",
                      "candidate","deployed","verify-2","verify-0"};
    const Words tasks{"py_cache","en_sky","ts_queue","en_shop","ru_rail","go_pool","en_city","rust_csv","en_clock","ru_weather"};
    require(data.size()==5&&data.at("tasks")==tasks&&count(data.at("context"))==1048576&&
            count(data.at("tokens"))==320&&data.at("columns")==Words{"first_ms","last_ms"},"bad pair setup");
    const auto& batches=data.at("batches");
    require(batches.is_array()&&batches.size()==names.size(),"incomplete pairs");
    std::map<Text,Run> runs;
    for(size_t i=0;i<names.size();++i){
        auto& row=batches[i];auto& times=row.at("times");
        const size_t n=i<13?10:20;
        require(row.size()==3&&str(row.at("label"))==names[i]&&times.is_array()&&times.size()==n,"wrong trial");
        Run r;
        r.matched=count(row.at("matched"));
        require(r.matched==n,"a result differs from the reference");
        for(size_t j=0;j<n;++j){
            auto& t=times[j];
            require(t.is_array()&&t.size()==2,"invalid timing");
            double a=real(t[0]),b=real(t[1]),s=(b-a)/1000;
            require(a>0&&s>0&&std::isfinite(319/s)&&b<80000,"invalid stream");
            size_t k=j<10?j:19-j;
            r.rates.push_back(319/s);
            if(k==0||k==2||k==5||k==7)r.code_s+=s;
            else r.prose_s+=s;
        }
        runs.emplace(names[i],std::move(r));
        answers+=n;
    }
    return runs;
}

Text compare(const std::map<Text,Run>& runs,const Words& labels,const Text& base,bool ru){
    std::ostringstream s;
    s<<tr(ru,"| Mode | Median | Overall | Code | Prose | Wins | Change |",
             "| Режим | Медиана | Все | Код | Текст | Победы | Разница |")
     <<"\n| :-- | --: | --: | --: | --: | --: | --: |\n";
    auto& control=runs.at(base);
    for(auto& label:labels){
        auto& r=runs.at(label);size_t wins=0;
        require(r.rates.size()==control.rates.size(),"unmatched comparisons");
        for(size_t j=0;j<r.rates.size();++j)wins+=r.rates[j]>control.rates[j];
        s<<"| `"<<label<<"` | "<<fmt(median(r.rates),ru)<<" | **"<<fmt(r.pooled(),ru)<<"** | "
         <<fmt(r.code(),ru)<<" | "<<fmt(r.prose(),ru)<<" | ";
        if(label==base){s<<"— | — |\n";continue;}
        double pct=100*(r.pooled()/control.pooled()-1);
        s<<wins<<"/"<<r.rates.size()<<" | "<<(pct>0?"+":"")<<fmt(pct,ru)<<"% |\n";
    }
    return s.str();
}

struct Span {
    double total{},experts{},projection{};
    void add(const Json& times){
        require(times.is_array()&&times.size()==21,"bad event count");
        double sum=0;
        for(auto& x:times){
            double v=real(x);require(v>=0&&v<200,"bad event time");sum+=v;
        }
        require(sum>0&&sum<400,"bad cycle time");
        total+=sum;
        experts+=real(times[10])+real(times[12]);
        projection+=real(times[5])+real(times[6]);
    }
};
struct Window{
    size_t n{};
    std::array<Span,2> rank{};
};
using Windows=std::array<Window,7>;
Windows samples(const Json& data){
    const Words labels{"layer_start","qkv","qb","index","attend","oa","ob","router","shared","plan",
        "gate","mid","down","setup","embed","features","final","norm","project","pick","read"};
    require(data.size()==2&&data.at("labels")==labels&&data.at("samples").is_array(),"wrong HIP labels");
    Windows groups{};
    for(auto& row:data.at("samples")){
        size_t width=count(row.at("rows"));
        require(row.size()==4&&width>=1&&width<=6&&count(row.at("marks"))==607,"bad verification width");
        auto& gpu=row.at("gpu_ms");auto& host=row.at("host_ms");
        require(gpu.is_array()&&host.is_array()&&gpu.size()==2&&host.size()==2,"missing device");
        for(size_t i=0;i<2;++i){
            Span host_only;
            host_only.add(host[i]);
            groups[width].rank[i].add(gpu[i]);
            groups[0].rank[i].add(gpu[i]);
        }
        ++groups[width].n;
        ++groups[0].n;
    }
    constexpr size_t counts[]={131,15,42,31,18,8,17};
    for(size_t i=0;i<groups.size();++i)require(groups[i].n==counts[i],"missing cycle");
    return groups;
}
Text table_cycles(const Windows& groups,bool ru){
    std::ostringstream s;
    s<<tr(ru,"| Rows | Cycles | A total | A experts | B total | B experts |",
             "| Строк | Циклов | A всего | A эксперты | B всего | B эксперты |")
     <<"\n| --: | --: | --: | --: | --: | --: |\n";
    for(size_t i=1;i<=groups.size();++i){
        const auto& entry=groups[i%groups.size()];
        s<<"| "<<(i==groups.size()?Text(tr(ru,"All","Все")):std::to_string(i))<<" | "<<entry.n<<" |";
        for(auto& rank:entry.rank)
            s<<" "<<fmt(rank.total/entry.n,ru)<<" | "<<fmt(rank.experts/entry.n,ru)<<" |";
        s<<'\n';
    }
    return s.str();
}
Text stage_chart(const Windows& groups,bool ru){
    // Bands show one cycle. The two ranks execute together.
    std::ostringstream s;
    constexpr View white="#f5f7ff",muted="#b7c4da",aqua="#52e2d4",gold="#ffb872",pale="#6e80b1";
    auto header=tr(ru,"DeepSeek verification time","Время проверки DeepSeek");
    s<<"<svg xmlns=\"http://www.w3.org/2000/svg\" role=\"img\" viewBox=\"0 0 720 580\" width=\"720\" height=\"580\">"
     <<"<title>"<<header<<"</title><rect width=\"720\" height=\"580\" rx=\"18\" fill=\"#111523\"/>"
     <<"<g font-family=\"Arial, sans-serif\">";
    auto label=[&](int x,int y,int size,View txt,View fill,bool bold=false,bool right=false){
        s<<"<text x=\""<<x<<"\" y=\""<<y<<"\" font-size=\""<<size<<"\" fill=\""<<fill<<"\""
         <<(bold?" font-weight=\"700\"":"")<<(right?" text-anchor=\"end\"":"")<<">"<<txt<<"</text>";
    };
    auto bar=[&](double x,int y,double w,int h,View color){
        s<<"<rect x=\""<<fixed(x,2)<<"\" y=\""<<y<<"\" width=\""<<fixed(w,2)
         <<"\" height=\""<<h<<"\" rx=\"2\" fill=\""<<color<<"\"/>";
    };
    label(26,41,28,header,white,true);
    label(26,73,18,tr(ru,"Mean per cycle, ms    /    131 samples per GPU",
                         "Среднее за цикл, мс    /    131 замер на каждой GPU"),muted);
    bar(26,96,18,14,aqua);label(53,110,18,tr(ru,"Experts","Эксперты"),white);
    bar(177,96,18,14,gold);label(204,110,18,tr(ru,"Attention output","Проекция внимания"),white);
    bar(425,96,18,14,pale);label(452,110,18,tr(ru,"Other","Остальное"),white);
    label(26,147,16,tr(ru,"Rows","Строк"),muted);
    label(690,147,16,tr(ru,"Total","Всего"),muted,false,true);
    double max_ms=0;
    for(auto& row:groups)for(auto& part:row.rank)max_ms=std::max(max_ms,part.total/row.n);
    const int axis=10*int(std::ceil(max_ms/10));
    const double scale=465./axis;
    for(int tick=0;tick<=axis;tick+=20){
        auto x=123+scale*tick;
        bar(x,159,1,388,"#303a53");
        label(int(x)-4,147,16,std::to_string(tick),muted);
    }
    for(size_t i=1;i<groups.size();++i){
        auto& row=groups[i];
        const int y=167+int(i-1)*65;
        label(39,y+30,23,std::to_string(i),white,true);
        for(size_t j=0;j<2;++j){
            auto& v=row.rank[j];
            const int pos=y+int(j)*24;
            label(89,pos+14,16,j?"B":"A",muted,true);
            double x=123;
            const std::array<View,3> colors{aqua,gold,pale};
            size_t segment=0;
            for(double ms:{v.experts,v.projection,v.total-v.experts-v.projection}){
                const double w=scale*ms/row.n;
                require(w>0,"empty chart interval");
                bar(x,pos,w,16,colors[segment++]);
                x+=w;
            }
            label(690,pos+15,19,fmt(v.total/row.n,ru),white,true,true);
        }
    }
    s<<"</g></svg>\n";
    return s.str();
}
} // namespace
PairReport pair_report(const Json& streams,const Json& profile,bool ru){
    PairReport out{};
    auto runs=read_runs(streams,out.answers);
    out.transfer=compare(runs,{"loader","dual-off","dual","dual+fast","fast","pin","dual+fast+pin"},"dual-off",ru);
    out.width=compare(runs,{"policy-0","policy-1","policy-2","policy-3","policy-4","policy-5"},"policy-0",ru);
    out.second=compare(runs,{"verify-0","verify-2"},"verify-0",ru);
    out.current=compare(runs,{"candidate","deployed"},"candidate",ru);
    auto groups=samples(profile);
    out.clocks=table_cycles(groups,ru);
    out.chart=stage_chart(groups,ru);
    return out;
}
} // namespace st::pages
