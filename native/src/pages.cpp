// Content-addressed URLs prevent a stale screenshot hiding a newly measured model.
#include "pages.hpp"
#include "replay.hpp"
#include "routes.hpp"
#include "serving.hpp"
#include "readers.hpp"
#include "transfers.hpp"
#include "ds_pair.hpp"
#include "projections.hpp"
namespace st::pages {
Text region(Text doc,View tag,View body){
    auto open="<!-- "+Text(tag)+" -->",close="<!-- /"+Text(tag)+" -->";
    auto a=doc.find(open),b=doc.find(close);
    require(a!=Text::npos&&b!=Text::npos&&a+open.size()<=b&&doc.rfind(open)==a&&doc.rfind(close)==b,"missing or duplicate marker "+Text(tag));
    doc.replace(a+open.size(),b-a-open.size(),"\n"+Text(trim(body))+"\n");
    return doc;
}
Text current_asset(View doc,View stem){
    auto base="assets/"+Text(stem);std::set<Text> paths;
    size_t i=0;
    while((i=doc.find(base,i))!=View::npos){
        auto start=i;i+=base.size();auto end=doc.find(".svg",i);
        if(end==View::npos)break;
        auto suffix=doc.substr(i,end-i);
        if(suffix.empty()||(suffix.starts_with("-v")&&is_hash(suffix.substr(2),12)))paths.emplace(doc.substr(start,end-start+4));
    }
    require(paths.size()==1,"missing or inconsistent illustration "+Text(stem));return *paths.begin();
}
Text fingerprint(View stem,View body){return "assets/"+Text(stem)+"-v"+sha256(body).substr(0,12)+".svg";}
namespace {
void replace(Text& doc,View old,View next){
    if(old==next)return;
    for(size_t p=0;(p=doc.find(old,p))!=Text::npos;p+=next.size())doc.replace(p,old.size(),next);
}
struct Files{
    std::map<Text,Text> bodies;
    Text& page(const Text& path){
        if(!bodies.contains(path))bodies.emplace(path,read_file(root()/path));
        return bodies.at(path);
    }
    void image(Text& doc,const Text& stem,Text body,const Words& also={}){
        auto url=fingerprint(stem,body);
        replace(doc,current_asset(doc,stem),url);
        for(auto& path:also){
            auto& target=page(path);replace(target,current_asset(target,stem),url);
        }
        bodies[url]=std::move(body);
    }
    void check(bool edit)const{
        for(auto& [name,body]:bodies){
            auto path=root()/name;
            require(relative_name(name)&&fs::canonical(path.parent_path())==path.parent_path(),"invalid output");
            if(fs::exists(fs::symlink_status(path))){
                require(fs::is_regular_file(fs::symlink_status(path)),"unexpected output type");
                if(read_file(path)==body)continue;
            }
            require(edit,name+" is out of date. Run pages --write and review the diff.");
            TempDir temp(path.parent_path());auto copy=temp.path/"ready";
            write_new(copy,body);fs::rename(copy,path);std::cout<<"Updated "<<name<<'\n';
        }
    }
};
Text highlights(bool ru,const Entry& ds,const Focus& f){
    auto med=fmt(ds.pair.central(),ru),code=fmt(f.code,ru),prose=fmt(f.prose,ru),all=fmt(ds.pair.pooled(),ru);
    auto ms=std::to_string(std::lround(ds.pair.first_ms()));
    auto pair=scan::full_comparison();
    auto direct=fmt(pair.direct.central(),ru),scanner=fmt(pair.scanner.central(),ru);
    auto delta=fmt(100*(pair.direct.central()/ds.pair.central()-1),ru);
    auto routes=st::routes::published();
    auto old=fmt(median(routes.all.samples[0].rates),ru),now=fmt(median(routes.all.samples[1].rates),ru);
    auto wins=std::to_string(routes.all.wins),pairs=std::to_string(routes.all.changes.size());
    if(ru)return "При окне 1М медиана по 20 коротким ответам составила **"+med+
        " ток/с**. По суммарному времени генерации получаем **"+code+"** на коде, **"+prose+
        "** на текстах и **"+all+" ток/с** на всём наборе. Медиана до первого токена составила "+ms+" мс.\n\n"+
        "При [повторе через локальный API](experiments/stream-languages/#deepseek-full) на тех же заданиях получили **"+direct+
        " ток/с** (+"+delta+"% к исходной медиане). С дополнительным разбором потока на C++ вышло **"+scanner+
        " ток/с**. Все 20 пар ответов совпали.\n\n"+
        "[Сравнение роутеров](experiments/stream-languages/#router-pair) на одном запущенном движке дало **"+old+
        " ток/с** через Rust и **"+now+" ток/с** через C++. C++ выиграл "+wins+" из "+pairs+
        " пар. Устойчивого ускорения генерации при смене роутера не обнаружили.";
    return "At 1M context the median across 20 short answers was **"+med+
        " tok/s**. Rates over total decode time were **"+code+"** on code, **"+prose+
        "** on prose and **"+all+" tok/s** overall. Median time to first token was "+ms+" ms.\n\n"+
        "A [repeat through the local API](experiments/stream-languages/#deepseek-full) on the same prompts reached **"+direct+
        " tok/s** (+"+delta+"% over the original median). Adding a C++ stream scanner gave **"+scanner+
        " tok/s**. All 20 pairs matched.\n\n"+
        "A [router comparison](experiments/stream-languages/#router-pair) on the same running engine gave **"+old+
        " tok/s** with Rust and **"+now+" tok/s** with C++. C++ won "+wins+" of "+pairs+
        " pairs. The test found no consistent decode gain from changing routers.";
}
}
void publish(bool edit){
    auto lock=json(root()/"engines/lock.json");
    require(lock.is_object()&&!lock.empty(),"missing engine pins");
    for(auto& [name,entry]:lock.items()){
        auto path=str(entry.at("patch"));
        require(relative_name(path)&&path.starts_with("engines/")&&fs::canonical(root()/path)==root()/path&&
            file_hash(root()/path)==str(entry.at("sha256")),"patch digest mismatch for "+name);
    }
    auto list=models();
    auto it=std::find_if(list.begin(),list.end(),[](auto& m){return m.id==deep;});
    require(it!=list.end(),"missing DeepSeek");
    auto& ds=*it;auto f=focus(ds);
    Files files;
    auto [times,checks]=detailed(list);
    auto& results=files.page("RESULTS.md");
    results=region(region(results,"results",times),"quality",checks);
    auto& history=files.page("ARCHIVE.md");history=region(history,"archive",archive());
    auto devices=json(root()/"experiments/serving/devices.json");
    auto serving_data=json(root()/"experiments/serving/streams.json");
    for(bool ru:{false,true}){
        auto check=serving::render(list,serving_data,ru);
        require(check.answers==150&&check.comparisons==70,"incomplete service run");
        auto& holdout=files.page(ru?"experiments/deepseek-projections/README.ru.md":"experiments/deepseek-projections/README.md");
        auto projection=projections(json(root()/"experiments/deepseek-projections/holdout.json"),ru);
        require(projection.answers==48,"incomplete long-form trials");
        holdout=region(holdout,"holdout",projection.comparison);
        auto matrix=projection_trials(json(root()/"experiments/deepseek-projections/streams.json"),ru);
        require(matrix.answers==220,"incomplete kernel trials");
        holdout=region(holdout,"short-repeat",matrix.repeat);
        holdout=region(holdout,"short-sweep",matrix.sweep);
        files.image(holdout,ru?"ds-holdout-ru":"ds-holdout",projection.chart);
        auto& pair_page=files.page(ru?"experiments/deepseek-pair/README.ru.md":"experiments/deepseek-pair/README.md");
        auto pair=pair_report(json(root()/"experiments/deepseek-pair/throughput.json"),
                              json(root()/"experiments/deepseek-pair/phases.json"),ru);
        require(pair.answers==210,"incomplete DeepSeek trials");
        pair_page=region(region(pair_page,"transfer",pair.transfer),"width",pair.width);
        pair_page=region(region(pair_page,"verification",pair.second),"current",pair.current);
        pair_page=region(pair_page,"cycles",pair.clocks);
        files.image(pair_page,ru?"ds-cycle-ru":"ds-cycle",pair.chart);
        auto& probe=files.page(ru?"experiments/strix-control/README.ru.md":"experiments/strix-control/README.md");
        auto exchange=transfers(json(root()/"experiments/strix-control/runs.json"),ru);
        probe=region(probe,"transfers",exchange.table);
        files.image(probe,ru?"strix-rdma-ru":"strix-rdma",exchange.chart,Words{ru?"LAB.ru.md":"LAB.md"});
        auto& longer=files.page(ru?"experiments/gufo-cover/long/README.ru.md":"experiments/gufo-cover/long/README.md");
        longer=region(longer,"controls",controls_table(json(root()/"experiments/gufo-cover/long/controls.json"),ru));
        longer=region(longer,"readers",reader_table(json(root()/"experiments/gufo-cover/long/runs.json"),ru));
        auto& current=files.page(ru?"experiments/serving/README.ru.md":"experiments/serving/README.md");
        current=region(region(current,"speeds",check.speeds),"split",check.split);
        current=region(current,"devices",serving::hardware(list,devices,ru));
        Text suffix=ru?"-ru":"";
        auto& doc=files.page(ru?"README.ru.md":"README.md");
        doc=region(region(doc,"models",table(list,ru)),"deepseek",highlights(ru,ds,f));
        auto cover="strix-halo"+suffix;
        files.image(doc,cover,read_file(root()/current_asset(doc,cover)));
        files.image(doc,"throughput"+suffix,overview(list,ru,false),ru?Words{}:Words{"RESULTS.md"});
        files.image(doc,"deepseek-1214"+suffix,detail(ds,f,ru,false),ru?Words{}:Words{"models/deepseek-v41-flash/README.md"});
        files.image(doc,"throughput-small"+suffix,overview(list,ru,true));
        files.image(doc,"deepseek-1214-small"+suffix,detail(ds,f,ru,true));
    }
    files.check(edit);
    check_links();
    for(auto& m:list)std::cout<<std::left<<std::setw(32)<<m.id<<std::right<<std::setw(7)<<fmt(m.pair.central())
        <<" tok/s · "<<fixed(m.pair.first_ms(),0)<<" ms · "<<m.pair.samples.size()<<" streams\n";
    std::cout<<"DeepSeek code "<<fmt(f.code)<<", prose "<<fmt(f.prose)<<", overall "<<fmt(ds.pair.pooled())<<", loader "<<fmt(f.before/f.after)<<"x\n";
}
}
