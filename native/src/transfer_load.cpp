// SPDX-License-Identifier: MIT
#include "transfer_load.hpp"
#include "../../experiments/verified-drafts/requests.hpp"

namespace st::relay {
namespace {
constexpr View deepseek="deepseek41-q2-pair";
Words order(const fs::path& file,size_t expected){
    std::istringstream input(read_file(root()/"experiments"/file));
    Words names;
    for(Text name;input>>name;)names.push_back(name);
    require(names.size()==expected+1 && names.front()=="warm" &&
            std::set<Text>(names.begin(),names.end()).size()==names.size(),"wrong load suite");
    names.erase(names.begin());
    return names;
}
Start start(const Json& s, u64 moved, u64 messages, size_t total,size_t correct,bool audit=false){
    require(s.size()==9 && count(s.at("requests"))==total && count(s.at("correct"))==correct &&
            correct<=total && count(s.at("moved"))==moved && count(s.at("messages"))==messages &&
            count(s.at("draft"))<=1,"invalid launch");
    Start r;
    r.draft=unsigned(count(s.at("draft")));
    r.ready=real(s.at("ready"));
    require(r.ready>0 && r.ready<600 && std::abs(r.ready*10-std::round(r.ready*10))<1e-8,
            "expected startup observations in tenths of a second");
    for(auto key:{"upload","read","load_ms"})
        require(s.at(key).is_array() && s.at(key).size()==2,"need both ranks");
    for(size_t i=0;i<2;++i){
        double seconds=count(s.at("load_ms").at(i))*.001;
        r.load=std::max(r.load,seconds);
        r.upload[i]=real(s.at("upload").at(i));
        const auto read=count(s.at("read").at(i));
        const double minimum=95569182720.0-(audit?0.:double(moved))+(i?0.:2.*moved);
        require(seconds>=10 && r.upload[i]>0 && r.upload[i]<=seconds &&
                seconds<=r.ready+.15 && r.ready<600 && read>=minimum*.98 && read<300000000000ULL,
                "inconsistent upload, load, read or ready observation");
        r.gb[i]=read/1e9;
    }
    return r;
}
void accumulate(Start& total,const Start& s,double n){
    total.ready+=s.ready/n;
    total.load+=s.load/n;
    for(unsigned i=0;i<2;++i){
        total.upload[i]+=s.upload[i]/n;
        total.gb[i]+=s.gb[i]/n;
    }
}
Text fmt(double d,bool ru,int precision=2){
    auto s=fixed(d,precision);
    if(ru)std::replace(s.begin(),s.end(),'.',',');
    return s;
}
}
Report verify(const Json& values,unsigned eighths){
    require(eighths>0 && eighths<8 && values.size()==6 && count(values.at("schema"))==1 &&
            str(values.at("alias"))==deepseek && count(values.at("share"))==eighths,"unexpected relay profile");
    return verify_launches(values,eighths,false);
}
Report verify_launches(const Json& values,unsigned eighths,bool striped,bool qwen){
    require(!(striped && qwen),"conflicting load modes");
    const View alias=qwen?"qwen-fast-pair":striped?"glm-pair":deepseek;
    const View family=qwen?"qwen":striped?"glm":"deepseek";
    const auto& diagnostic=values.at("diagnostic");
    const auto& pairs=values.at("pairs");
    const auto& tests=values.at("requests");
    require(pairs.is_array() && pairs.size()==8 &&
            tests.is_array() && tests.size()==63+(pairs.size()-2)*5,"incomplete launch dataset");

    Report report;
    report.striped=striped;
    report.qwen=qwen;
    if(qwen){
        report.share=eighths;
        report.messages=count(diagnostic.at("counts").at(1));
        report.bytes=count(diagnostic.at("counts").at(2));
    }else if(striped){
        report.bytes=count(diagnostic.at("wire"));
        report.messages=count(diagnostic.at("counts").at(2));
    }else{
    report.share=eighths;
    report.bytes=11946147840ULL*eighths;
    report.messages=count(diagnostic.at("messages"));
    constexpr u64 batch=32u<<20;
    require(report.messages>=(report.bytes+batch-1)/batch && report.messages<=120+report.bytes/(batch*0.77),
            "invalid packet count");
    }
    auto names=order("verified-drafts/study.txt",28);
    auto mirror=order("verified-drafts/mirror.txt",28);
    require(std::equal(names.rbegin(),names.rend(),mirror.begin()),"suite order changed");
    const auto extra=order("verified-drafts/depth.txt",7);
    const auto short_set=order("paired-load/rjoin.txt",5);
    require(short_set==Words{"ledger","tool","array","calc","en_sky"},"different repeat test");
    names.insert(names.end(),extra.begin(),extra.end());
    Suite suite;
    std::set<unsigned> seeds;
    size_t cursor=0;
    size_t diagnostic_correct=0;
    for(size_t i=0;i<pairs.size();++i){
        const auto& p=pairs.at(i);
        const auto& tasks=i==0?names:i==1?mirror:short_set;
        require(p.size()==4 && count(p.at("seed"))>0 && count(p.at("seed"))<=100000 &&
                p.at("order")==((i%2)?"BA":"AB"),"wrong test direction");
        unsigned seed=unsigned(count(p.at("seed")));
        require(seeds.insert(seed).second,"same seed twice");
        size_t correct=0;
        for(size_t j=0;j<tasks.size();++j){
            const auto& r=tests.at(cursor++);
            const auto& task=tasks[j];
            auto test=fixed_task(suite,Text(alias),Text(family),task,seed);
            const auto& body=test.spec.at("body");
            require(r.size()==6 && count(r.at("pair"))==i+1 && str(r.at("task"))==task &&
                    count(r.at("prompt"))>0 && str(r.at("request"))==sha256(body.dump()),
                    "changed request for "+task);
            const auto& left=r.at("base");
            const auto& right=r.at("trial");
            drafts::verify_pair(left,right,count(body.at("max_tokens")),task);
            bool ok=left.at("ok").get<bool>();
            correct+=ok;
            if(!i && std::find(short_set.begin(),short_set.end(),task)!=short_set.end())diagnostic_correct+=ok;
            report.all.append(left,right);
            if(i<2 && j<28)report.primary.append(left,right);
        }
        auto before=qwen?qwen_start(p.at("base"),false,tasks.size(),correct):
                           striped?stripe_start(p.at("base"),false,tasks.size(),correct):
                            start(p.at("base"),0,0,tasks.size(),correct);
        auto after=qwen?qwen_start(p.at("trial"),true,tasks.size(),correct):
                          striped?stripe_start(p.at("trial"),true,tasks.size(),correct):
                           start(p.at("trial"),report.bytes,report.messages,tasks.size(),correct);
        if(striped)require(p.at("base").at("steady")==p.at("trial").at("steady"),
                           "different post-load traffic");
        report.pairs.push_back({str(p.at("order")),seed,before,after,tasks.size(),correct});
        accumulate(report.base,before,pairs.size());
        accumulate(report.trial,after,pairs.size());
        report.faster+=after.ready<before.ready;
    }
    if(qwen)qwen_start(diagnostic,true,short_set.size(),diagnostic_correct,true);
    else if(striped)stripe_start(diagnostic,true,short_set.size(),diagnostic_correct,true);
    else start(diagnostic,report.bytes,report.messages,short_set.size(),diagnostic_correct,true);
    require(report.primary.n==56 && report.all.n==tests.size(),"wrong primary denominator");
    return report;
}
Spread stability(const Report& r){
    // Work in tenths to avoid depending on the order of floating point sums.
    require(r.pairs.size()==8,"four pairs per launch order required");
    struct Sum {
        long a=0,b=0;
        double saving() const { return 100.0*(a-b)/a; }
    };
    std::array<Sum,8> ticks;
    Sum full;
    for(size_t i=0;i<8;++i){
        const auto& item=r.pairs.at(i);
        require(item.order==(i%2?"BA":"AB") && item.before.ready>=1 && item.before.ready<600 &&
                item.after.ready>=1 && item.after.ready<600,"invalid pair in sensitivity check");
        auto& t=ticks.at(i);
        t={std::lround(10*item.before.ready),std::lround(10*item.after.ready)};
        full.a+=t.a;
        full.b+=t.b;
    }
    std::array<double,8> without{};
    for(size_t i=0;i<8;++i){
        without[i]=Sum{full.a-ticks[i].a,full.b-ticks[i].b}.saving();
    }
    // Each draw selects one intact pair from its own order. The 16 bits
    // enumerate every sequence of eight two-bit indices with replacement.
    std::vector<double> samples(65536);
    for(size_t mask=0;mask<samples.size();++mask){
        Sum draw;
        for(unsigned j=0;j<8;++j){
            const auto& t=ticks[2*((mask>>(2*j))&3u)+(j&1u)];
            draw.a+=t.a;
            draw.b+=t.b;
        }
        samples[mask]=draw.saving();
    }
    std::sort(samples.begin(),samples.end());
    const auto trim=samples.size()/40;
    const auto bounds=std::minmax_element(without.begin(),without.end());
    return {samples[trim],samples[samples.size()-1-trim],*bounds.first,*bounds.second};
}
Text intro(const Report& r,bool ru){
    const auto& a=r.base;
    const auto& b=r.trial;
    Text ready=fmt(a.ready,ru)+" → "+fmt(b.ready,ru);
    auto n=std::to_string(r.pairs.size());
    auto exact=std::to_string(r.all.n);
    auto gain=fmt(100*(1-b.ready/a.ready),ru,1);
    auto gb=fmt(r.bytes/1e9,ru);
    if(r.striped || r.qwen){
        const auto disk=fmt(a.read(),ru)+" → "+fmt(b.read(),ru);
        const auto warm=fmt(r.primary.base.seconds,ru)+" → "+fmt(r.primary.patch.seconds,ru);
        const auto rate=fmt(r.primary.base.rate(),ru)+" → "+fmt(r.primary.patch.rate(),ru);
        return ru?
            "До готовности API в среднем **"+ready+" с** (−"+gain+"%) за "+n+
            " пар запусков. Суммарное чтение с дисков **"+disk+" ГБ**. Все "+exact+
            " ответа совпали. Проверки прошли "+std::to_string(r.all.ok)+
            ". После загрузки 56 основных запросов заняли **"+warm+" с**. Скорость генерации **"+rate+" ток/с**."
            :"Mean time until the API was ready **"+ready+" s** (down "+gain+"%) across "+n+
            " launch pairs. Combined process reads **"+disk+" GB**. All "+exact+
            " responses matched, with "+std::to_string(r.all.ok)+
            " passing checks. After startup, the 56 main requests took **"+warm+" s**. Decode rate **"+rate+" tok/s**.";
    }
    return ru?
        "Среднее время до готовности API **"+ready+" с** (сокращение на "+gain+"%). "
        "Станция с более быстрым SSD передаёт второй "+gb+" ГБ. "
        "Ускорение в "+std::to_string(r.faster)+" из "+n+" пар запусков. "
        "По "+exact+" запросам ответы совпали, проверку прошли "+std::to_string(r.all.ok)+"."
        :"Mean time until the API was ready **"+ready+" s** (down "+gain+"%). "
        "The faster SSD supplied "+gb+" GB to its peer. "
        "Faster in "+std::to_string(r.faster)+" of "+n+" launch pairs. "
        "All "+exact+" response pairs matched, with "+std::to_string(r.all.ok)+" passing checks.";
}
Text table(const Report& r,bool ru){
    auto l=[=](View a,View b){return Text(ru?b:a);};
    auto pair=[&](double a,double b){return fmt(a,ru)+" → "+fmt(b,ru);};
    std::ostringstream s;
    if(r.striped || r.qwen)s<<l("| Order · seed | Ready, s | Load, s | SSD 0, GB | SSD 1, GB | Total, GB | Passed |",
                        "| Порядок · seed | API, с | Загрузка, с | SSD 0, ГБ | SSD 1, ГБ | Всего, ГБ | Прошли |")
                    <<"\n|:--|--:|--:|--:|--:|--:|--:|\n";
    else s<<l("| Order · seed | Ready, s | Slower load, s | SSD 0, GB | SSD 1, GB | Draft rank | Passed |",
         "| Порядок · seed | API, с | Загрузка, с | SSD 0, ГБ | SSD 1, ГБ | Черновик на узле | Прошли |")
     <<"\n|:--|--:|--:|--:|--:|--:|--:|\n";
    auto times=[&](const Start& a,const Start& b){
        s<<pair(a.ready,b.ready)<<" | "<<pair(a.load,b.load)<<" | "<<pair(a.gb[0],b.gb[0])
         <<" | "<<pair(a.gb[1],b.gb[1])<<" | ";
    };
    for(const auto& row:r.pairs){
        s<<"| "<<row.order<<" · "<<row.seed<<" | ";
        times(row.before,row.after);
        if(r.striped || r.qwen)s<<pair(row.before.read(),row.after.read());
        else s<<row.before.draft<<" → "<<row.after.draft;
        s<<" | "<<row.correct<<"/"<<row.requests<<" |\n";
    }
    s<<"| **"<<l("Mean","Среднее")<<"** | ";times(r.base,r.trial);
    if(r.striped || r.qwen)s<<pair(r.base.read(),r.trial.read())<<" | ";
    else s<<"— | ";
    s<<"— |\n\n"<<l("Total process reads, mean per start","Общее чтение процессами за запуск в среднем")
     <<" **"<<pair(r.base.read(),r.trial.read())<<l(" GB"," ГБ")<<"**. "
     <<l("Engine decode on the first 28 tasks in both orders","Генерация в движке на 28 заданиях в обоих порядках")
     <<" **"<<pair(r.primary.base.rate(),r.primary.patch.rate())<<l(" tok/s"," ток/с")<<"**. "
     <<l("Matched responses include failed checks.","Совпали в том числе ответы с ошибками.")<<"\n";
    auto direction=[&](View name){
        double x=0,y=0;
        size_t n=0,faster=0,ties=0;
        std::vector<double> base,trial;
        for(const auto& item:r.pairs){
            if(name!="all" && name!=item.order)continue;
            ++n;
            x+=item.before.ready;
            y+=item.after.ready;
            base.push_back(item.before.ready);
            trial.push_back(item.after.ready);
            faster+=item.before.ready>item.after.ready;
            ties+=item.before.ready==item.after.ready;
        }
        auto median=[](auto& values){
            std::sort(values.begin(),values.end());
            auto m=values.size()/2;
            return (values[m-1]+values[m])*.5;
        };
        require(n>0 && n%2==0 && x>0,"missing order");
        s<<"| "<<(name=="all"?l("All","Вместе"):Text(name))<<" | "<<pair(x/n,y/n)
         <<" | "<<pair(median(base),median(trial))<<" | "<<faster<<"/"<<n<<" | "
         <<ties<<" | "<<n-faster-ties<<" |\n";
    };
    s<<"\n"<<l("| Order | Mean readiness, s | Median, s | Faster | Tied | Slower |",
                "| Порядок | Среднее до готовности, с | Медиана, с | Быстрее | Ничья | Медленнее |")
     <<"\n|:--|--:|--:|--:|--:|--:|\n";
    for(View order:{"AB","BA","all"})direction(order);
    const auto spread=stability(r);
    auto range=[&](double low,double high){
        return "**"+fmt(low,ru)+"% … "+fmt(high,ru)+"%**";
    };
    s<<"\n"<<l("Reduction in mean time to readiness after leaving out any one pair",
               "Сокращение среднего времени до готовности при исключении любой одной пары")
     <<" "<<range(spread.omit_low,spread.omit_high)<<". "
     <<l("Central 95% of the paired bootstrap estimates",
         "Центральные 95% оценок при парной бутстреп-выборке")
     <<" "<<range(spread.low,spread.high)<<".\n\n"
     <<l("The calculation uses 100 × (1 − sum B / sum A). Each resample keeps four AB and four BA pairs. "
         "It enumerates all 65,536 choices with replacement, keeping both times in a pair together. "
         "This describes sensitivity to these starts. It cannot remove changes in disk speed over time.",
         "Расчёт по формуле 100 × (1 − сумма B / сумма A). В каждой выборке сохраняются четыре пары AB и четыре BA. "
         "Перебраны все 65 536 вариантов с возвращением. Времена внутри пары остаются вместе. "
         "Интервал показывает чувствительность к этим запускам. Дрейф скорости SSD он не устраняет.")<<"\n";
    return s.str();
}
} // namespace st::relay
