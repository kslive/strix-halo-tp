#include "pages.hpp"
using namespace st;
using namespace st::pages;
int main(){return command([]{
    auto first=fingerprint("throughput","x"),second=fingerprint("throughput","y");
    Text doc="<source srcset=\"assets/throughput-small-v0123456789ab.svg\"><img src=\""+first+"\">";
    require(first!=second&&current_asset(doc,"throughput")==first,"asset cache key");
    rejects([&]{current_asset(doc+second,"throughput");});
    rejects([]{region("incomplete","models","x");});
    rejects([]{region("<!-- /x -->\n<!-- x -->","x","a");});
    require(targets("<source media=\"(max-width: 600px)\" srcset=\"assets/m.svg\">")==Words{"assets/m.svg"},"picture tag");
    require(targets("[![a](chart.svg)](RESULTS.md#details)")==Words{"chart.svg","RESULTS.md#details"},"nested links");
    const auto live=json(model_dir(deep)/"deployed.json");
    require(deployment(live).samples.size()==20,"deployed series");
    auto reject_live=[&](auto edit){
        auto t=live;
        edit(t);
        rejects([&]{deployment(t);});
    };
    reject_live([](Json& t){t["hostname"]="unexpected";});
    reject_live([](Json& t){t["preview"]="unknown";});
    reject_live([](Json& t){t["selector"]="unknown";});
    reject_live([](Json& t){t["temperature"]=1;});
    reject_live([](Json& t){t["speed"][1]["digest"]=Text(64,'b');});
    reject_live([](Json& t){
        t["speed"][1]["digest"]=Text(64,'b');
        t["speed"][18]["digest"]=Text(64,'b');
    });
    reject_live([](Json& t){t["speed"][1]["seconds"]=0;});
    reject_live([](Json& t){t["speed"][1]["rate"]=real(t.at("speed")[1].at("rate"))+.001;});
    reject_live([](Json& t){t["speed"][1]["visible"]=0;});
    reject_live([](Json& t){t["speed"][1]["task"]="extra";});
    reject_live([](Json& t){t["speed"][8]["raw"]="extra";});
    auto data=json(model_dir(deep)/"speed-1m.json");auto& rows=data.at("speed");
    decode(rows);std::swap(rows[1],rows[2]);rejects([&]{decode(rows);});
    std::swap(rows[1],rows[2]);rows[0]["last"]=rows[0]["first"];rejects([&]{decode(rows);});
    auto list=current(models(),json(root()/"experiments/read-ahead/runs.json"));
    auto i=std::find_if(list.begin(),list.end(),[](auto& m){return m.id==deep;});
    require(i!=list.end(),"missing DeepSeek");
    auto f=focus(*i);
    for(bool ru:{false,true}){
        auto readme=read_file(root()/(ru?"README.ru.md":"README.md"));auto page=table(list,ru);
        for(bool narrow:{false,true}){
            auto chart=overview(list,ru,narrow),ds=detail(*i,f,ru,narrow);
            for(auto& m:list)require(chart.find(m.name)!=Text::npos&&page.find(m.name)!=Text::npos&&
                chart.find(fmt(m.pair.central(),ru))!=Text::npos,"missing model or measurement");
            require(ds.find(ru?"Медиана 20 ответов":"Median of 20 answers")!=Text::npos&&
                    ds.find(ru?"общее время генерации":"total decode time")!=Text::npos,
                    "label median and aggregate separately");
            for(double value : {i->pair.central(),i->pair.pooled(),f.code,f.prose})
                require(ds.find(fmt(value,ru))!=Text::npos,"missing DeepSeek summary rate");
            Text tail=narrow?"-small":"";if(ru)tail+="-ru";
            for(auto& [stem,pic]:std::array<std::pair<Text,Text>,2>{{{"throughput"+tail,chart},{"deepseek-1214"+tail,ds}}}){
                auto path=current_asset(readme,stem);
                require(read_file(root()/path)==pic,"chart differs from "+path+" generated "+fingerprint(stem,pic));
                require(path==fingerprint(stem,pic),"old cache key");
            }
        }
        require(page.find(big)==Text::npos&&page.find(mini)==Text::npos,"retired models in table");
    }
});}
