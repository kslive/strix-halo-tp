// SPDX-License-Identifier: MIT
#include "loop_history.hpp"

namespace st::history {
namespace {
constexpr std::array<u64,12> sizes{256,512,768,1024,2048,4096,8192,16384,32768,65536,131072,262144};
Text decimal(double v,bool ru){
    auto s=fixed(v,2);
    if(ru)std::replace(s.begin(),s.end(),'.',',');
    return s;
}
Text span(const Range& r,bool ru){
    return decimal(r.low,ru)+"–"+decimal(r.high,ru)+"×";
}
struct Series {
    std::vector<double> all, ab, ba;
    Series(const Json& a) {
        require(a.is_array() && a.size()==12,"expected 6 AB and 6 BA measurements");
        for(size_t i=0;i<12;++i){
            auto& x=a.at(i);
            require(x.is_number() && real(x)>0 && real(x)<1e6,"invalid time per join");
            all.push_back(real(x));
            (i%2 ? ba : ab).push_back(real(x));
        }
    }
};
}
Report summarize(const Json& rows){
    require(rows.is_array() && rows.size()==144,"expected two runs on two GPUs in three formats");
    std::set<std::tuple<u64,u64,Text,u64>> unique;
    Report out;
    for(const auto& row:rows){
        require(row.is_array() && row.size()==8,"join record size");
        auto run=count(row.at(0)),gpu=count(row.at(1)),n=count(row.at(3));
        auto type=str(row.at(2));
        require(run>=1 && run<=2 && gpu<=1 && one_of(type,{"q8_0","q4_0","f16"}) &&
                std::find(sizes.begin(),sizes.end(),n)!=sizes.end() && count(row.at(4))==256 &&
                count(row.at(5))==(n>=131072?2u:n>=32768?4u:8u),"join dimensions");
        require(unique.emplace(run,gpu,type,n).second,"duplicate join series");
        const Series base(row.at(6)),tail(row.at(7));
        const double ratio=median(base.all)/median(tail.all);
        int wins=0;
        for(size_t i=0;i<12;++i)wins+=tail.all[i]<base.all[i];
        const bool passes=wins>=9 && median(tail.ab)<median(base.ab) && median(tail.ba)<median(base.ba);
        auto& m=out[type][n];
        if(m.high==0) m={ratio,ratio,passes};
        else {
            m.low=std::min(m.low,ratio);
            m.high=std::max(m.high,ratio);
            m.both_orders=m.both_orders && passes;
        }
    }
    return out;
}
Text table(const Report& report,bool ru){
    std::ostringstream s;
    s<<(ru?"| История, строк | Q8_0 | F16 | Q4_0 |\n":"| History rows | Q8_0 | F16 | Q4_0 |\n")
     <<"| --: | --: | --: | --: |\n";
    for(auto n:sizes){
        s<<"| "<<n<<" |";
        for(auto type:{"q8_0","f16","q4_0"}){
            auto& r=report.at(type).at(n);
            auto mark=r.both_orders?"**":"";
            s<<" "<<mark<<span(r,ru)<<mark<<" |";
        }
        s<<"\n";
    }
    return s.str();
}

Text chart(const Report& report,bool ru,bool small){
    const auto& q=report.at("q8_0");
    auto tr=[&](View en,View alt){return ru?alt:en;};
    const int width=small?644:1060, height=small?818:698;
    const int left=small?143:204, right=width-(small?215:226);
    const int start=small?270:235, step=small?63:53;
    auto scale=[&](double v){return left+(1+std::log2(v))*(right-left)/6.0;};
    std::ostringstream s;
    s<<"<svg xmlns=\"http://www.w3.org/2000/svg\" viewBox=\"0 0 "<<width<<" "<<height
     <<"\" width=\""<<width<<"\" height=\""<<height<<"\" role=\"img\" font-family=\"-apple-system,Segoe UI,Arial,sans-serif\">\n"
     <<"<title>"<<tr("Q8 cache join speedup per GPU","Ускорение объединения кэша Q8 на одном GPU")<<"</title>\n"
     <<"<defs><linearGradient id=\"sky\" x2=\"1\" y2=\"1\"><stop stop-color=\"#172944\"/>"
     <<"<stop offset=\"1\" stop-color=\"#101328\"/></linearGradient></defs>\n";
    auto rect=[&](double x,double y,double w,double h,View color,int r){
        s<<"<rect x=\""<<x<<"\" y=\""<<y<<"\" width=\""<<w<<"\" height=\""<<h
         <<"\" rx=\""<<r<<"\" fill=\""<<color<<"\"/>\n";
    };
    auto label=[&](double x,double y,int px,int weight,View ink,View value,View anchor="start"){
        s<<"<text x=\""<<x<<"\" y=\""<<y<<"\" fill=\""<<ink<<"\" font-size=\""<<px<<"\" font-weight=\""<<weight
         <<"\" text-anchor=\""<<anchor<<"\">"<<value<<"</text>\n";
    };
    auto line=[&](double x1,double y1,double x2,double y2,View color,int w){
        s<<"<line x1=\""<<x1<<"\" x2=\""<<x2<<"\" y1=\""<<y1<<"\" y2=\""<<y2
         <<"\" stroke=\""<<color<<"\" stroke-width=\""<<w<<"\" stroke-linecap=\"round\"/>\n";
    };
    const View white="#F4F7FF",muted="#B6C7E4",mint="#64E9D1",amber="#FFB780";
    rect(0,0,width,height,"url(#sky)",22);
    rect(28,28,8,22,mint,4);
    label(50,47,20,700,mint,tr("GLM 5.4   /   GPU MICROBENCHMARK","GLM 5.4   /   ТЕСТ ОПЕРАЦИИ НА GPU"));
    label(28,small?103:107,small?35:43,750,white,tr("Joining two KV caches","Объединение двух кэшей KV"));
    label(29,small?147:150,small?23:24,500,muted,tr("Q8_0  ·  256 rows in the local window","Q8_0  ·  256 строк в локальном окне"));
    if(small)label(29,182,22,500,muted,tr("Two runs on each Radeon 8060S","Два прогона на каждой Radeon 8060S"));
    else label(width-32,149,22,500,muted,tr("Two runs on each Radeon 8060S","Два прогона на каждой Radeon 8060S"),"end");
    const int end=start+6*step;
    const int caption=start-43;
    label(28,caption,small?20:22,600,muted,tr("Rows","Строки"));
    label(width-28,caption,small?20:22,600,muted,tr("Speedup","Ускорение"),"end");
    for(int v:{1,2,4,8,16,32}){
        if(!small || v==1 || v==4 || v==16 || v==32)
            label(scale(v),caption,small?18:20,600,v==1?white:muted,std::to_string(v)+"×","middle");
        line(scale(v),caption+16,scale(v),end+24,v==1?"#8096BD":"#304461",v==1?2:1);
    }
    int y=start;
    for(u64 n:{256,768,2048,8192,32768,131072,262144}){
        const auto& r=q.at(n);
        require(r.low>=.5 && r.high<=32,"join ratio outside chart scale");
        const auto ink=r.both_orders?mint:amber;
        label(28,y+8,small?23:24,600,white,std::to_string(n));
        label(width-28,y+8,small?23:26,700,ink,span(r,ru),"end");
        line(left,y,right,y,"#293C57",5);
        line(scale(r.low),y,scale(r.high),y,ink,11);
        for(double value:{r.low,r.high})
            s<<"<circle cx=\""<<scale(value)<<"\" cy=\""<<y<<"\" r=\"4\" fill=\"#132037\"/>\n";
        y+=step;
    }
    rect(26,end+52,width-52,height-end-72,"#0C1528",15);
    label(43,end+82,small?21:23,600,white,tr("1× means equal time. Below 1× is slower.","1× — то же время. Меньше 1× — медленнее."));
    label(43,end+115,small?20:21,500,muted,tr("One join, including restore and readback.","Один вызов с восстановлением и чтением."));
    s<<"</svg>\n";
    return s.str();
}
} // namespace st::history
