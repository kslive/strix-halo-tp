// SPDX-License-Identifier: MIT
#pragma once
#include "common.hpp"

namespace st::upload {
inline Text number(double v,int places,bool ru){
    auto s=fixed(v,places);
    if(ru)std::replace(s.begin(),s.end(),'.',',');
    return s;
}
struct Record {
    Text model;
    std::array<std::vector<double>,2> times;
    std::vector<double> saved;
    std::array<double,2> rate{};
    u64 passed=0,bytes=0,tensors=0,verified=0;
    double reduction()const{return 100*(1-median(times[1])/median(times[0]));}
};
using Rows=std::array<Record,2>;
inline Rows validate(const Json& doc){
    const auto& repeat=doc.at("repeats");
    const auto& pilot=doc.at("probes");
    const auto& audit=doc.at("audits");
    require(doc.size()==3 && repeat.is_array() && repeat.size()==16 && pilot.is_array() &&
            pilot.size()==4 && audit.is_array() && audit.size()==2,"GLM load study shape");
    Rows rows{};
    for(int q=0;q<2;++q){
        auto& m=rows[q];
        m.model=q?"LoopAware IQ2":"Compact IQ1M";
        const Text set=q?"loop-iq2":"iq1-m";
        m.bytes=q?213822948104ULL:173952774920ULL;
        m.tensors=q?693:468;
        m.verified=q?210256527360ULL:169727754240ULL;
        const auto& a=audit[q];
        require(a.size()==6 && a.at("weights")==set && count(a.at("disk_count"))==1500 &&
                count(a.at("disk_check"))==m.bytes && count(a.at("split_count"))==m.tensors &&
                count(a.at("rank0_check"))==m.verified/2 && count(a.at("rank1_check"))==m.verified/2,
                "incomplete GLM load audit");
        auto verify=[&](const Json& r,int k,bool probe){
            const auto time=count(r.at("ready_ms"));
            const auto& hash=r.at("output");
            require(r.is_object() && r.size()==12 && r.at("weights")==set &&
                    r.at("stage")== (k?"paired":"original") && time>=1000 && time<=490000 && time%100==0,
                    "bad startup observation");
            const auto& swap=r.at("boot_swap_pages");
            const auto& peak=r.at("service_swap_peak");
            require(swap.is_array() && peak.is_array() && swap.size()==2 && peak.size()==2,
                    "incomplete swap counters");
            for(int rank:{0,1}){
                const auto p=count(swap[rank]);
                const bool missing=peak[rank].is_null();
                require(missing?(p==0 && probe && k==0 && q==0):count(peak[rank])==0,
                        "swap guard failed");
            }
            const auto n=probe?11u:3u;
            require(hash.is_array() && hash.size()==n && count(r.at("correct"))<=n,"request count");
            std::set<Text> seen;
            for(const auto& token:hash){
                const auto s=str(token);
                require(s.size()==64 && s.find_first_not_of("0123456789abcdef")==Text::npos &&
                        seen.insert(s).second,"response fingerprint");
            }
            const auto peak_bytes=count(r.at("peak_buffers"));
            require(count(r.at("disk_bytes"))==(k?m.bytes:0) && count(r.at("split_bytes"))==(k?m.verified:0) &&
                    count(r.at("splits"))==(k?m.tensors:0) &&
                    (k?(peak_bytes>0 && peak_bytes<=3221225472ULL):peak_bytes==0),"upload counters");
            const auto& speed=r.at("speed_us");
            require(speed.is_array() && speed.size()==(probe?4:0),"speed row count");
            if(probe){
                std::vector<double> rates;
                for(const auto& pair:speed){
                    require(pair.is_array() && pair.size()==2,"bad stream timer");
                    const auto first=count(pair[0]),last=count(pair[1]);
                    require(first>0 && first<last && last<=600000000,"invalid API clocks");
                    rates.push_back(319e6/double(last-first));
                }
                m.rate[k]=median(rates);
                require(count(r.at("correct"))>=4,"speed tasks incomplete");
                m.passed=count(r.at("correct"))-4;
            }else m.times[k].push_back(time/1000.);
        };
        auto equal=[](const Json& x,const Json& y){
            require(x.at("output")==y.at("output") && x.at("correct")==y.at("correct"),
                    "startup comparison changed a reply");
        };
        for(int k:{0,1})verify(pilot[2*q+k],k,true);
        equal(pilot[2*q],pilot[2*q+1]);
        for(int trial=0;trial<4;++trial){
            const int start=trial*4+2*(q^(trial%2));
            const int offset=(trial==1 || trial==2)?1:0;
            const auto& before=repeat[start+offset];
            const auto& after=repeat[start+1-offset];
            verify(before,0,false);verify(after,1,false);
            equal(before,after);
            if(trial)equal(before,repeat[2*q]);
            m.saved.push_back(m.times[0].back()-m.times[1].back());
        }
    }
    return rows;
}
inline Text summary(const Rows& rows,bool ru){
    std::ostringstream s;
    auto word=[=](View a,View b){return Text(ru?b:a);};
    s<<word("Median time until the API responds, four fresh starts per setting.",
            "Медиана времени до готовности API для нового процесса, четыре запуска на режим.")<<" ";
    for(const auto& row:rows){
        s<<"**"<<row.model<<"** "<<number(median(row.times[0]),2,ru)<<" → "<<number(median(row.times[1]),2,ru)
         <<word(" s"," с")<<" ("<<(row.reduction()<0?"+":"−")<<number(std::abs(row.reduction()),1,ru)<<"%). ";
    }
    s<<word("All 24 paired checks returned the same output. Generation speed is reported separately.",
            "Совпали все 24 пары ответов. Скорость генерации измерялась отдельно.");
    return s.str();
}
inline Text table(const Rows& rows,bool ru){
    auto tr=[=](View a,View b){return Text(ru?b:a);};
    auto range=[=](const auto& v){
        const auto [low,high]=std::minmax_element(v.begin(),v.end());
        return number(median(v),2,ru)+" ("+number(*low,1,ru)+"–"+number(*high,1,ru)+")";
    };
    std::ostringstream s;
    s<<tr("| Target | Original, s | Paired upload, s | Seconds saved per pair | Faster |",
          "| Веса | Исходный запуск, с | Две очереди, с | Экономия в паре, с | Быстрее |")
     <<"\n| :-- | --: | --: | --: | --: |\n";
    for(const auto& row:rows){
        s<<"| "<<row.model<<" | "<<range(row.times[0])<<" | "<<range(row.times[1])<<" | "<<range(row.saved)<<" | "
         <<std::count_if(row.saved.begin(),row.saved.end(),[](auto n){return n>0;})<<"/4 |\n";
    }
    s<<"\n"<<tr("### Four 320-token answers in a separate run","### Четыре ответа по 320 токенов в отдельном запуске")<<"\n\n"
     <<tr("| Target | Original, tok/s | Paired upload, tok/s | Passed on both | Equal answers |",
          "| Веса | Исходно, ток/с | Две очереди, ток/с | Верно в обоих | Совпадений |")
     <<"\n| :-- | --: | --: | --: | --: |\n";
    for(const auto& row:rows){
        s<<"| "<<row.model<<" | "<<number(row.rate[0],3,ru)<<" | "<<number(row.rate[1],3,ru)<<" | "
         <<row.passed<<"/7 | 11/11 |\n";
    }
    s<<"\n"<<tr("### Byte comparisons outside the timed runs","### Побайтовая проверка вне замеров времени")<<"\n\n"
     <<tr("| Target | Re-read from disk, bytes | Dual uploads | Read back per GPU, bytes |",
          "| Веса | Сверено с диском, байт | Парных загрузок | Считано с каждой GPU, байт |")
     <<"\n| :-- | --: | --: | --: |\n";
    for(const auto& row:rows)s<<"| "<<row.model<<" | "<<row.bytes<<" | "<<row.tensors<<" | "<<row.verified/2<<" |\n";
    return s.str();
}
} // namespace st::upload
