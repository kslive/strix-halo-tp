// Read archived timing fields. No historical worker is built or executed.
#include "replay.hpp"
namespace st::scan {
namespace {
constexpr std::array<View,4> names={"direct","python","cpp","rust"};
constexpr std::array<View,4> prompts={"py_cache","en_sky","ts_queue","ru_rail"};
struct Timing{
    u64 intervals=0,ns=0;
    void append(const Json& r){
        auto first=count(r.at("first_ns")),last=count(r.at("last_ns"));
        require(first>0&&last>first&&count(r.at("tokens"))==320&&r.at("matched").get<bool>()&&
                count(r.at("bytes"))&&count(r.at("chunks")),"bad live stream");
        intervals+=319;ns=add(ns,last-first);
    }
    double rate()const{require(intervals==1276&&ns,"bad rotation");return intervals*1.e9/ns;}
};
double micros(const Json& record,View key,u64 rounds,u64 repeats){
    require(count(record.at("rounds"))==rounds&&count(record.at("repeats"))==repeats,"incorrect repetitions");
    auto& data=record.at("elapsed_ns").at(key);
    require(data.is_array()&&data.size()==rounds,"missing replay");
    std::vector<double> times;
    for(auto& t:data){auto ns=real(t);require(ns>0&&ns<1e15&&std::floor(ns)==ns,"empty timer");times.push_back(ns);}
    auto us=median(times)/(1000.*repeats);
    require(std::abs(us-real(record.at("us_per_stream").at(key)))<.00051,"incorrect replay result");
    return us;
}
void deepseek(const Json& d){
    auto& rows=d.at("rows");auto& replay=d.at("replay");auto& checks=d.at("checks");
    require(rows.is_array()&&replay.is_array()&&rows.size()==16&&replay.size()==8&&
            count(checks.at("streams"))==96&&count(checks.at("frames"))==898,"incomplete DeepSeek run");
    std::array<std::vector<double>,2> rates;
    std::vector<double> timings;
    std::array<u64,2> duration{};
    for(size_t block=0;block<2;block++){
        std::array<Timing,2> groups;
        std::array<const Json*,4> control{};
        for(size_t i=0;i<8;i++){
            const auto& row=rows.at(block*8+i);
            auto task=block?3-i%4:i%4,reader=(i/4+task+block)%2;
            require(getstr(row,"task")==prompts[task]&&getstr(row,"language")== (reader?"cpp":"direct")&&
                    count(row.at("round"))==i/4+1&&count(row.at("block"))==block+1,"unexpected reader rotation");
            groups[reader].append(row);
            rates[reader].push_back(319.e9/(count(row.at("last_ns"))-count(row.at("first_ns"))));
            if(!reader)control.at(task)=&row;
        }
        std::cout<<"DeepSeek block "<<block+1;
        for(unsigned n=0;n<2;++n){
            std::cout<<(n?"  C++ ":"  direct ")<<fixed(groups[n].rate(),2);
            duration[n]=add(duration[n],groups[n].ns);
        }
        std::cout<<" tok/s\n";
        for(size_t i=0;i<4;i++){
            auto& item=replay.at(block*4+i);
            require(control[i]&&getstr(item,"task")==prompts[i]&&count(item.at("block"))==block+1&&
                    count(control[i]->at("bytes"))==count(item.at("bytes"))&&
                    count(control[i]->at("chunks"))==count(item.at("packets")),"wrong DeepSeek replay");
            timings.push_back(micros(item,"cpp",7,32));
        }
    }
    for(unsigned i=0;i<2;++i){
        std::cout<<(i?"  C++ ":"  direct ")<<fixed(median(rates[i]),2)<<" median, "
                 <<fixed(2552.e9/duration[i],2)<<" pooled tok/s\n";
    }
    std::cout<<"16 matching replies, 8 replays, "<<fixed(median(timings),2)<<" us per stream\n";
}
void model(const Json& d){
    auto& rows=d.at("rows");auto& via=d.at("via");auto& replay=d.at("replay");
    require(rows.size()==16&&via.size()==4&&replay.size()==4,"incomplete comparison");
    std::array<Timing,5> g{};std::map<Text,const Json*> control;
    for(size_t i=0;i<16;++i){
        auto& row=rows.at(i);auto round=i/4;auto lang=(round+i)%4;
        auto task=str(row.at("task"));
        require(task==prompts[i%4]&&getstr(row,"language")==names[lang]&&count(row.at("round"))==round+1,"rotation");
        g[lang].append(row);if(!lang)control.emplace(task,&row);
    }
    for(size_t i=0;i<4;++i){
        require(getstr(via.at(i),"task")==prompts[i],"API order");g[4].append(via.at(i));
    }
    std::array<std::vector<double>,4> timings;
    for(auto& r:replay){
        auto task=str(r.at("task"));auto& ref=*control.at(task);
        require(count(ref.at("bytes"))==count(r.at("bytes"))&&count(ref.at("chunks"))==count(r.at("packets")),"wrong replay");
        for(size_t k=1;k<4;++k)timings[k].push_back(micros(r,names[k],7,32));
        control.erase(task);
    }
    require(control.empty(),"missing replay task");
    std::cout<<str(d.at("model"))<<"\n    tok/s";
    for(size_t i=0;i<5;++i)std::cout<<"    "<<(i==4?"api":names[i])<<' '<<fixed(g[i].rate(),2);
    std::cout<<"\n    us per whole stream";
    for(size_t i=1;i<4;++i)std::cout<<"    "<<names[i]<<' '<<fixed(median(timings[i]),2);
    std::cout<<"\n    difference "<<fixed((median(timings[1])-median(timings[2]))/1000.,3)<<" ms per 320-token answer\n";
}
}
void history(){
    auto dir=root()/"experiments/stream-languages";
    auto full=full_comparison();
    for(auto g:{&full.direct,&full.scanner}){
        auto code=g->group({"py","ts","go","rust"}),prose=g->group({"en","ru"});
        require(code.samples.size()==8&&prose.samples.size()==12,"unexpected workload");
        std::cout<<"DeepSeek full "<<(g==&full.direct?"direct":"C++ scanner")<<"  median "<<fixed(g->central(),2)
                 <<"  pooled "<<fixed(g->pooled(),2)<<"  code "<<fixed(code.pooled(),2)<<"  prose "<<fixed(prose.pooled(),2)
                 <<" tok/s  first "<<fixed(g->first_ms(),1)<<" ms\n";
    }
    std::cout<<"20 matched pairs. Additional scanner faster on "<<full.wins<<" / 20\n";
    deepseek(json(dir/"deepseek-cpp.json"));
    auto data=json(dir/"results.json");std::set<Text> seen;
    require(data.is_array()&&data.size()==4,"expected four models");
    for(auto& d:data){require(seen.insert(str(d.at("model"))).second,"duplicate benchmark");model(d);}
    std::cout<<"80 live responses and 16 grouped replays verified\n";
    auto fixture=json(dir/"synthetic-archive.json");
    require(fixture.is_array()&&fixture.size()==6,"missing synthetic order");
    std::cout<<"Archived CPU-only fixture, microseconds per stream";
    for(View key:{"cpp","rust","rattle"}){
        std::vector<double> times;
        for(auto& item:fixture){
            auto& timing=item.at("synthetic");auto& checks=item.at("checks");
            require(count(checks.at("streams"))==92&&count(checks.at("frames"))==888&&
                    count(timing.at("bytes"))==59744&&count(timing.at("packets"))==321,"unexpected fixture");
            times.push_back(micros(timing,key,15,256));
        }
        std::cout<<"    "<<key<<" "<<fixed(median(times),3);
    }
    std::cout<<'\n';
}
}
