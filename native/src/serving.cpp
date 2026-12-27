// Recheck router measurements without replacing the single-vs-pair controls.
#include "serving.hpp"
namespace st::serving {
Text hardware(const pages::List& models,const Json& counters,bool ru){
    using pages::tr;
    require(counters.is_object()&&counters.size()==models.size(),"incomplete device table");
    std::ostringstream s;
    s<<tr(ru,"| Model | GPU % | Free GiB | Peak °C | RDMA GB |","| Модель | GPU % | Своб. ГиБ | Пик °C | RDMA ГБ |")
     <<"\n| :-- | --: | --: | --: | --: |\n";
    for(auto& m:models){
        auto& both=counters.at(m.id);
        require(both.is_array()&&both.size()==2,"expected two devices");
        std::array<double,2> traffic{};
        for(size_t i=0;i<2;++i){
            auto& d=both[i];auto& bytes=d.at("rdma_bytes");auto& lost=d.at("rdma_rx_lost");
            require(bytes.is_array()&&lost.is_array()&&bytes.size()==4&&lost.size()==4,"expected four RDMA lanes");
            for(size_t j=0;j<4;++j){
                auto size=count(bytes.at(j));
                require(size>0&&!count(lost.at(j)),"inactive lane or frame loss");traffic[i]+=size/1.e9;
            }
            double span=real(d.at("span_s")),busy=real(d.at("gpu_busy_pct")),gap=real(d.at("max_gap_s"));
            require(span>1&&gap>=.24&&gap<.5&&std::abs(span*4+1-count(d.at("samples")))<2&&busy>0&&busy<=100&&
                    real(d.at("available_min_gib"))>0&&real(d.at("gtt_peak_gib"))>0&&real(d.at("sensor_mean_w"))>0&&
                    real(d.at("temperature_peak_c"))>0&&count(d.at("lan_bytes")),"invalid device samples");
        }
        // Both ranks observe the same transfer. Count each byte at one end only.
        require(std::abs(traffic[0]-traffic[1])<.03*traffic[0],"inconsistent byte counts");
        s<<"| ["<<m.name<<"](../../models/"<<m.id<<"/) | ";
        for(auto key:{"gpu_busy_pct","available_min_gib","temperature_peak_c"}){
            for(size_t i=0;i<2;++i){
                auto val=fixed(real(both[i].at(key)),View(key)=="available_min_gib"?1:0);
                if(ru)std::replace(val.begin(),val.end(),'.',',');
                s<<val<<(i==0?" / ":" | ");
            }
        }
        s<<pages::fmt(traffic[0],ru)<<" |\n";
    }
    return s.str();
}
Report render(const pages::List& models,const Json& data,bool ru){
    using pages::tr;
    Report out;std::ostringstream main,split;
    auto n=[&](double v){return pages::fmt(v,ru);};
    require(data.is_object()&&data.size()==models.size()&&!models.empty(),"missing or extra models");
    main<<tr(ru,"| Model | Reference | C++ API | Pooled | TTFT |","| Модель | База | API C++ | По времени | TTFT |")
        <<"\n| :-- | --: | --: | --: | --: |\n";
    split<<tr(ru,"| Model | Code | Prose | ≥50 tok/s | Same reply |","| Модель | Код | Текст | ≥50 ток/с | Совпало |")
         <<"\n| :-- | --: | --: | --: | --: |\n";
    for(auto& model:models){
        const auto& rows=data.at(model.id);
        auto reverse=model.id==muse;
        auto metrics=pages::decode(rows,reverse);
        auto code=metrics.group({"py","ts","go","rust"}),prose=metrics.group({"en","ru"});
        const size_t passes=reverse?1:2;
        require(code.samples.size()==4*passes&&prose.samples.size()==6*passes,"unexpected task split");
        auto total=metrics.samples.size();
        size_t matches=0,threshold=0;
        for(size_t i=0;i<total;++i){
            auto& row=rows[i];auto& r=metrics.samples[i];r.check(320);
            require(count(row.at("prompt"))&&getstr(row,"finish")=="length"&&
                real(row.at("visible"))==r.first&&row.contains("same"),"invalid response");
            require(r.same.has_value()==(i>=10),"expected one comparison per repeated prompt");
            if(r.same.has_value()){
                auto& earlier=rows[total-1-i];
                require(row.at("task")==earlier.at("task")&&row.at("prompt")==earlier.at("prompt"),"mismatched prompt");
                if(*r.same){
                    require(row.at("chars")==earlier.at("chars"),"mismatched output length");++matches;
                }
                ++out.comparisons;
            }
            threshold+=r.rate>=50;
        }
        out.matches+=matches;out.answers+=total;
        Text link="["+Text(model.name)+"](../../models/"+Text(model.id)+"/)";
        main<<"| "<<link<<" | "<<n(model.pair.central())<<" | **"<<n(metrics.central())<<"** | "<<n(metrics.pooled())
            <<" | "<<fixed(metrics.first_ms(),0)<<tr(ru," ms"," мс")<<" |\n";
        split<<"| "<<link<<" | "<<n(code.central())<<" | "<<n(prose.central())<<" | "<<threshold<<"/"<<total
             <<" | "<<(reverse?"—":std::to_string(matches)+"/10")<<" |\n";
    }
    out.speeds=main.str();out.split=split.str();return out;
}
}
