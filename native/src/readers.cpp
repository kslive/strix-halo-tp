// Long responses may end early. Combine token counts and decode time, not per-request rates.
#include "readers.hpp"
#include "bench.hpp"
#include "pages.hpp"
#include "weights.hpp"
namespace st {
namespace {
struct Durations{
    std::uint64_t tokens=0;
    double seconds=0;
    size_t answers=0;
    void add(const Json& r){
        const auto n=count(r.at("tokens"));
        const double t=real(r.at("first")),end=real(r.at("last"));
        const auto finish=str(r.at("finish"));
        require(n>=2&&n<=2048&&t>0&&end>t&&(finish=="stop"||(n==2048&&finish=="length")),
                "invalid long answer");
        tokens+=n-1;seconds+=end-t;++answers;
    }
    double rate()const{require(answers>0&&seconds>0,"empty group");return tokens/seconds;}
};
struct Result{
    std::array<Durations,3> times;
    size_t equal=0,wins=0;
    void add(const Json& rows,const Text& name){
        for(size_t i=0;i<times.size();++i)times[i].add(rows.at(i));
        const auto& base=rows.at(1);
        const auto& test=rows.at(2);
        if(test.at("equal").get<bool>()){
            require(test.at("tokens")==base.at("tokens")&&test.at("finish")==base.at("finish"),"mismatched verdict");
            ++equal;
        }
        Durations a,b;a.add(base);b.add(test);
        wins+=b.rate()>a.rate();
        require(str(base.at("task"))==name,"task order changed");
    }
};
}
Text reader_table(const Json& data,bool ru){
    using pages::tr;
    Suite suite;
    std::ostringstream s;
    s<<tr(ru,"| Model | Order | Stock | Mode 0 | Mode 4 | 4 vs 0 | Wins | Same |",
             "| Модель | Порядок | Штатный | Режим 0 | Режим 4 | 4 к 0 | Побед | Совпало |")
     <<"\n| :-- | :-- | --: | --: | --: | --: | --: | --: |\n";
    require(data.is_object()&&data.size()==2,"expected both Qwen4 variants");
    for(auto model:{q4,uncensored}){
        const auto& runs=data.at(Text(model));
        require(runs.is_object()&&runs.size()==6,"expected three runs per order");
        std::array<Result,5> groups{};
        for(size_t pass=0;pass<2;++pass){
            auto order=pass?Text("reverse"):Text("forward");
            auto plan=suite.plan("trial","qwen","long-"+order,0);
            for(size_t i=0;i<10;++i){
                auto name=str(plan.at(i+1).at("task"));
                auto rows=Json::array();
                for(auto mode:{"stock","0","4"}){
                    const auto& a=runs.at(order+"-"+mode);
                    require(a.is_array()&&a.size()==10,"expected ten answers");
                    const auto& r=a.at(i);
                    require(r.is_object()&&r.size()==6&&str(r.at("task"))==name&&r.at("equal").is_boolean(),"unexpected fields");
                    if(View(mode)=="0")require(r.at("equal").get<bool>(),"control cannot differ from itself");
                    rows.push_back(r);
                }
                const bool code=one_of(name,{"py_cache","ts_queue","go_pool","rust_csv"});
                groups[pass].add(rows,name);groups[2].add(rows,name);groups[code?3:4].add(rows,name);
            }
        }
        std::array<View,5> labels=ru?std::array<View,5>{"Прямой","Обратный","Оба","Код","Текст"}:
            std::array<View,5>{"Forward","Reverse","Both","Code","Prose"};
        for(size_t j=0;j<groups.size();++j){
            auto& g=groups[j];auto n=g.times[1].answers;
            require(n==std::array<size_t,5>{10,10,20,8,12}[j],"unbalanced composition");
            const double change=100*(g.times[2].rate()/g.times[1].rate()-1);
            s<<"| "<<(model==q4?"A3B":"Uncensored")<<" | "<<labels[j]<<" | ";
            for(const auto& t:g.times)s<<fixed(t.rate(),2)<<" | ";
            s<<(change>0?"+":"")<<fixed(change,2)<<"% | "<<g.wins<<"/"<<n<<" | "<<g.equal<<"/"<<n<<" |\n";
        }
    }
    return s.str();
}
}
