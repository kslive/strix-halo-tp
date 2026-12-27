// Each entry already combines the ranks. Keep the four paired replicates distinct.
#include "transfers.hpp"
#include "pages.hpp"
namespace st {
Transfers transfers(const Json& data,bool ru) {
    using pages::tr;
    using pages::fmt;
    constexpr std::array<unsigned,9> sizes{64,4096,12288,16384,24576,32768,49152,98304,262144};
    constexpr std::array<bool,8> direct{false,true,true,false,true,false,false,true};
    const auto& runs=data.at("runs");
    const auto& bytes=data.at("bytes");
    require(data.is_object()&&data.size()==4&&bytes.is_array()&&bytes.size()==sizes.size()&&
            runs.is_array()&&runs.size()==direct.size()&&count(data.at("warmups"))==10&&
            count(data.at("repetitions"))==240,"incomplete transfer experiment");
    for(size_t j=0;j<runs.size();++j) {
        const auto& r=runs.at(j);
        require(r.is_object()&&r.size()==3&&str(r.at("path"))==(direct[j]?"direct":"host"),
                "unexpected transfer order");
        for(auto metric:{"p50","p90"}) {
            const auto& row=r.at(metric);
            require(row.is_array()&&row.size()==sizes.size(),"incomplete quantile row");
        }
    }
    std::ostringstream s,art;
    auto title=tr(ru,"GPU exchange time","Время обмена между GPU");
    art<<R"(<svg xmlns="http://www.w3.org/2000/svg" width="760" height="552" viewBox="0 0 760 552" role="img" aria-labelledby="title desc">)"
       <<"<title id=\"title\">"<<title<<"</title><desc id=\"desc\">"
       <<tr(ru,"Median time saved at each payload size. Positive values favour direct transfers.",
                "Экономия времени для каждого размера данных. Положительное значение соответствует выигрышу прямого обмена.")
       <<R"(</desc><rect width="760" height="552" rx="18" fill="#121522"/><g font-family="Arial, Helvetica, sans-serif" fill="#f3f5ff">)";
    auto label=[&](int x,int y,int size,View word,View color,View anchor="start"){
        art<<"<text x=\""<<x<<"\" y=\""<<y<<"\" font-size=\""<<size<<"\" text-anchor=\""<<anchor
           <<"\" font-weight=\"600\" fill=\""<<color<<"\">"<<word<<"</text>\n";
    };
    constexpr View muted="#aebad5",light="#f3f5ff",good="#57e5d1",bad="#ff9974";
    label(27,45,29,title,light);
    label(27,78,18,tr(ru,"Median time saved with direct RDMA · four paired runs",
                        "Выигрыш прямого RDMA по медиане · четыре пары запусков"),muted);
    // Axis from -20% to +40%. Negative bars run left from the vertical zero line.
    for(int tick=-20;tick<=40;tick+=10){
        int x=294+8*tick;
        art<<"<path d=\"M"<<x<<" 130v389\" stroke=\""<<(tick?"#2d3348":"#bac7de")<<"\" stroke-width=\""<<(tick?1:2)<<"\"/>";
        label(x,118,16,(tick>0?"+":Text{})+std::to_string(tick)+"%",muted,"middle");
    }
    s<<tr(ru,"| Payload | Host p50 | Direct p50 | Time saved | Wins | Host p90 | Direct p90 |",
             "| Данные | Через RAM p50 | Прямой p50 | Экономия | Побед | RAM p90 | Прямой p90 |")
     <<"\n| :-- | --: | --: | --: | --: | --: | --: |\n";
    for(size_t i=0;i<sizes.size();++i) {
        require(count(bytes.at(i))==sizes[i],"unexpected payload");
        std::array<std::vector<double>,2> p50,p90;
        for(size_t j=0;j<runs.size();++j) {
            const auto& run=runs.at(j);
            const auto& a=run.at("p50").at(i);
            const auto& b=run.at("p90").at(i);
            require(a.is_number()&&b.is_number(),"invalid time");
            auto x=real(a),y=real(b);
            require(x>0&&y>=x&&y<1e9,"invalid quantile order or time");
            p50[direct[j]].push_back(x);
            p90[direct[j]].push_back(y);
        }
        auto h=median(p50[0]),g=median(p50[1]);
        size_t wins=0;
        for(size_t k=0;k<4;++k)wins+=p50[1][k]<p50[0][k];
        double saved=100*(1-g/h);
        const auto color=saved>=0?good:bad;
        auto y=151+static_cast<int>(i)*43;
        Text size=std::to_string(i?sizes[i]/1024:sizes[i])+" "+
                  Text(i?tr(ru,"KiB","КиБ"):tr(ru,"B","Б"));
        require(saved>=-20&&saved<=40,"adjust transfer chart limits for new measurements");
        double width=std::abs(saved)*8;
        art<<"<rect x=\""<<fixed(saved<0?294-width:294,2)<<"\" y=\""<<y-10<<"\" width=\""<<fixed(width,2)
           <<"\" height=\"20\" rx=\"4\" fill=\""<<color<<"\"/>";
        label(27,y+7,20,size,light);
        label(734,y+7,21,(saved>0?"+":"")+fmt(saved,ru)+"%",color,"end");
        s<<"| "<<(i?sizes[i]/1024:sizes[i])<<" "
         <<(i?tr(ru,"KiB","КиБ"):tr(ru,"B","Б"))<<" | "<<fmt(h,ru)<<" | "<<fmt(g,ru)
         <<" | "<<(saved>0?"+":"")<<fmt(saved,ru)<<"% | "<<wins<<"/4 | "
         <<fmt(median(p90[0]),ru)<<" | "<<fmt(median(p90[1]),ru)<<" |\n";
    }
    art<<"</g></svg>\n";
    return {s.str(),art.str()};
}
}
