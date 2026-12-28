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
    auto evidence=json(root()/"experiments/read-ahead/summary.json");
    const Json pick={{"qwen4-35b-a3b","line8"}};
    const auto fresh=trials(list,evidence,pick,"holdout","verify");
    const auto mixed=trials(list,evidence,pick,"holdout","repeat");
    require(fresh.size()==1&&mixed.size()==1&&fresh[0].total==24&&mixed[0].total==24,
            "select one full comparison per order experiment");
    rejects([&]{trials(list,evidence,pick,"holdout","sweep");});
    rejects([&]{trials(list,evidence,pick,"short","missing");});
    rejects([&]{trials(list,evidence,pick,"short","repeat","missing");});
    auto bad=evidence;
    for(const auto& row:evidence.at("comparisons")){
        if(str(row.at("model"))=="qwen4-35b-a3b" && str(row.at("to"))=="line8" &&
           str(row.at("suite"))=="holdout" && str(row.at("stage"))=="verify" &&
           count(row.at("n"))==24){bad["comparisons"].push_back(row);break;}
    }
    rejects([&]{trials(list,bad,pick,"holdout","verify");});
    const auto profile_table=model_trials(evidence,q4,"line8");
    for(auto line:{"Tuning · 320","Other prompts · mixed","Other prompts · fresh","First token, ms","Faster prompts","Answer checks"})
        require(profile_table.find(line)!=Text::npos,"missing model comparison");
    rejects([&]{model_trials(bad,q4,"line8");});
    rejects([&]{model_trials(evidence,q4,"missing");});
    auto invalid=evidence;
    for(auto& row:invalid.at("comparisons")){
        if(str(row.at("model"))==q4&&str(row.at("to"))=="line8"&&
           str(row.at("suite"))=="short"&&str(row.at("stage"))=="repeat"&&
           str(row.at("from"))=="base")row["prompts_won"]=11;
    }
    rejects([&]{model_trials(invalid,q4,"line8");});
    auto prior=std::find_if(list.begin(),list.end(),[](auto& m){return m.id==q4;});
    require(prior!=list.end(),"missing Qwen4 profile");
    auto candidate=*prior;candidate.profile="test";
    for(bool small:{false,true}){
        auto plot=profile_chart(*prior,candidate,small);
        require(plot.find("LRU cache")!=Text::npos&&plot.find("Weather")!=Text::npos,"profile chart");
    }
    candidate.pair.samples.pop_back();
    rejects([&]{profile_chart(*prior,candidate,false);});
    rejects([&]{profile_chart(*i,candidate,true);});
    const auto runs=json(root()/"experiments/read-ahead/runs.json");
    const auto drafts=json(root()/"experiments/read-ahead/price/drafts.json");
    require(run_totals(runs,pick,false).find("A3B")!=Text::npos,"missing response totals");
    require(!draft_counts(list,drafts,runs.at("runs")).empty(),"missing draft counts");
    {
        auto wrong=drafts;
        wrong["records"]["qwen4-35b-a3b"]["width-default"][0][1]=0;
        rejects([&]{draft_counts(list,wrong,runs.at("runs"));});
    }
    {
        auto wrong=runs;
        wrong["runs"]["a3b-line8-speed-1"]["rows"][0][6]=Text(64,'x');
        rejects([&]{run_totals(wrong,pick,true);});
    }
    {
        auto wrong=evidence;
        auto& table=wrong["comparisons"];
        bool changed=false;
        for(auto& row:table){
            if(str(row.at("model"))=="qwen4-35b-a3b"&&str(row.at("to"))=="line8"&&
               str(row.at("stage"))=="verify"&&str(row.at("suite"))=="short"&&row.at("control").contains("cache")){
                row["control"]["cache"]["full"]=30;changed=true;break;
            }
        }
        require(changed,"missing cache control");
        rejects([&]{warm_prompts(runs,wrong,false);});
    }
    auto f=focus(*i);
    for(bool ru:{false,true}){
        auto readme=read_file(root()/(ru?"README.ru.md":"README.md"));auto page=table(list,ru);
        for(bool narrow:{false,true}){
            auto chart=overview(list,ru,narrow),ds=detail(*i,f,ru,narrow);
            require(readme.find(trim(page))!=Text::npos,"README numbers differ from the model table");
            require(chart.find(ru?"Медиана API":"API median")!=Text::npos,"missing API label");
            size_t cursor=0;
            for(size_t n=0;n<list.size();++n){
                const auto& m=list.at(n);
                auto start=chart.find(">"+Text(m.name)+"</text>",cursor);
                require(start!=Text::npos,"missing or out-of-order model");
                auto end=n+1==list.size()?chart.size():chart.find(">"+Text(list.at(n+1).name)+"</text>",start+1);
                require(end!=Text::npos&&end>start,"unknown chart row");
                auto row=chart.substr(start,end-start);
                auto pair=fmt(m.pair.central(),ru);
                auto one=m.single?fmt(*m.single,ru):Text("—");
                require(row.find(">"+pair+"</text>")!=Text::npos&&row.find(one+"</text>")!=Text::npos&&
                        row.find(">"+gain(m,ru)+"</text>")!=Text::npos,"incomplete model row");
                auto line="["+Text(m.name)+"](models/"+Text(m.id)+"/) · "+m.window()+" | "+one+
                          " | **"+pair+"** | "+gain(m,ru)+" |";
                require(page.find(line)!=Text::npos,"main table does not match the chart row");
                cursor=end;
            }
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
