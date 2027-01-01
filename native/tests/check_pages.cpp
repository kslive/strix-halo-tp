#include "pages.hpp"
using namespace st;
using namespace st::pages;
namespace {
// Exercise a change of rank and gain without modifying any measurement on disk.
void check_promotion(const Json& data) {
    Json trio={{"format",data.at("format")},{"columns",data.at("columns")},
               {"runs",Json::object()},{"comparisons",Json::array()}};
    for (Text suite:{"speed","smoke","quality"}) {
        const Text before="pilot-"+suite,after="live-"+suite;
        const auto& original=data.at("runs").at("a3b-line8-"+suite+"-1");
        trio["runs"][before]=original;
        trio["runs"][after]=original;
        trio["comparisons"].push_back({{"stage","api"},{"before",Json::array({before})},
                                       {"after",Json::array({after})}});
    }
    auto& rows=trio["runs"]["live-speed"]["rows"];
    // Twenty requests with an even median. The pooled rate is different.
    require(rows.size()==20,"expected two passes");
    for(size_t n=0;n<rows.size();++n){
        auto& row=rows.at(n);
        row[4]=real(row.at(3))+319.0/(100.0+static_cast<double>(n));
    }
    const auto original=models();
    const auto before=std::find_if(original.begin(),original.end(),[](auto& m){return m.id==q4;});
    const auto next=current(original,trio);
    const auto after=std::find_if(next.begin(),next.end(),[](auto& m){return m.id==q4;});
    require(before!=original.end()&&after!=next.end()&&before->single&&before->single==after->single&&
            after->profile=="line8"&&after->checks&&fmt(after->pair.central())=="109.50"&&
            fmt(after->pair.pooled())!="109.50","promote only the pair with the right statistic");
    require(std::is_sorted(next.begin(),next.end(),[](auto& a,auto& b){
        return a.pair.central()>b.pair.central();
    }),"rank models after promotion");
    for(bool ru:{false,true}){
        auto speed=fmt(109.5,ru),delta=gain(*after,ru);
        const auto sources="["+Text(after->engine)+"]("+Text(before->link)+") · [line8](models/"+
                           Text(after->id)+"/#matched-engine-tests)";
        require(table(next,ru).find(" | **"+speed+"** | "+delta+" | "+sources)!=Text::npos,
                "missing API update in model table");
        for(bool narrow:{false,true}){
            const auto pic=overview(next,ru,narrow);
            const auto timing=response_chart(next,ru,narrow);
            require(timing!=response_chart(original,ru,narrow) &&
                    timing.find(">"+speed+"</text>")!=Text::npos &&
                    timing.find(">"+delta+"</text>")!=Text::npos &&
                    timing.find(">"+fmt(after->pair.pooled(),ru)+"</text>")==Text::npos,
                    "timings must use the same new API median and gain");
            require(pic!=overview(original,ru,narrow)&&pic.find(">"+speed+"</text>")!=Text::npos&&
                    pic.find(">"+delta+"</text>")!=Text::npos,"missing API update in overview");
        }
    }
    {
        auto recheck=trio;
        for(auto& run:recheck["runs"])run["profile"]="base";
        const auto repeated=current(original,recheck);
        auto it=std::find_if(repeated.begin(),repeated.end(),[](auto& m){return m.id==q4;});
        require(it!=repeated.end()&&it->profile=="base"&&it->checks&&it->single==before->single&&
                fmt(it->pair.central())=="109.50","same profile retest");
        for(bool ru:{false,true}){
            const auto body=table(repeated,ru);
            require(body.find("[base](models/"+Text(q4)+"/#current-two-gpu-api)")!=Text::npos &&
                    body.find("line8")==Text::npos,"retested control is distinct from experimental profile");
        }
    }
    auto invalid=[&](auto edit){
        auto broken=trio;
        edit(broken);
        rejects([&]{current(original,broken);});
    };
    invalid([](Json& t){
        t["comparisons"].erase(2);
        t["runs"].erase("pilot-quality");
        t["runs"].erase("live-quality");
    });
    invalid([](Json& t){t["runs"]["live-speed"]["rows"][5][6]=Text(64,'b');});
    invalid([](Json& t){t["runs"]["live-smoke"]["profile"]="base";});
    invalid([](Json& t){
        auto& pass=t["runs"]["live-quality"]["rows"][3][7];
        pass=!pass.get<bool>();
    });
    invalid([](Json& t){
        const auto extra=t.at("comparisons").at(0);
        t["comparisons"].push_back(extra);
    });
}
} // namespace
int main(){return command([]{
    auto first=fingerprint("throughput","x"),second=fingerprint("throughput","y");
    Text doc="<source srcset=\"assets/throughput-small-v0123456789ab.svg\"><img src=\""+first+"\">";
    require(first!=second&&current_asset(doc,"throughput")==first,"asset cache key");
    rejects([&]{current_asset(doc+second,"throughput");});
    rejects([]{region("incomplete","models","x");});
    rejects([]{region("<!-- /x -->\n<!-- x -->","x","a");});
    require(targets("<source media=\"(max-width: 600px)\" srcset=\"assets/m.svg\">")==Words{"assets/m.svg"},"picture tag");
    size_t columns=0;
    check_table("| Model | Rate | Data |",columns);
    rejects([&]{check_table("|:--|--:|",columns);});
    check_table("|:--|--:|:--|",columns);
    check_table("| A | 1 | a\\|b |",columns);
    check_table("",columns);
    require(!columns,"table should end at a blank line");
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
    const auto historic=json(root()/"experiments/read-ahead/runs.json");
    const auto snapshots=api_snapshots();
    auto list=serving(models(),historic,snapshots);
    {
        const auto first=json(root()/"experiments/block-schedule/previous/deepseek-v41-flash.json");
        const auto second=json(root()/"experiments/paired-load/previous/deepseek-v41-flash.json");
        const auto third=json(root()/"experiments/field-transfer/previous/deepseek-v41-flash.json");
        const auto fourth=json(root()/"experiments/repeated-edits/previous/deepseek-v41-flash.json");
        const auto& fifth=snapshots.at(Text(deep));
        for(bool ru:{false,true}){
            const auto v=deep_pairs(first,second,ru,&third,&fourth,&fifth);
            require(v.find(ru?"Прогноз полей → правки":"Field prediction → edits")!=Text::npos,
                    "missing fifth comparison");
        }
        auto altered=fifth;
        altered["sets"]["speed"]["rows"][0][6]=Text(64,'x');
        rejects([&]{(void)deep_pairs(first,second,false,&third,&fourth,&altered);});
        rejects([&]{(void)deep_pairs(first,second,false,&third,nullptr,&fifth);});
        for(bool ru:{false,true}){
            const auto v=deep_pairs(first,second,ru,&third,&fourth);
            require(v.find(ru?"Загрузчик → прогноз полей":"Shared reads → field prediction")!=Text::npos,
                    "missing fourth comparison");
        }
        auto damaged=fourth;
        damaged["sets"]["speed"]["rows"][0][6]=Text(64,'x');
        rejects([&]{(void)deep_pairs(first,second,false,&third,&damaged);});
        rejects([&]{(void)deep_pairs(first,second,false,nullptr,&fourth);});
        for(bool ru:{false,true}){
            const auto data=deep_pairs(first,second,ru,&third);
            require(data.find(ru?"B → новый загрузчик":"B → shared reads")!=Text::npos,"missing third comparison");
        }
        auto mismatch=third;
        mismatch["control"]["smoke"]["rows"][0][6]=Text(64,'a');
        rejects([&]{(void)deep_pairs(first,second,false,&mismatch);});
        {
            auto back=json(root()/"experiments/block-schedule/previous/deepseek-reverse.json");
            for(bool local:{true,false}) {
                auto table=deep_orders(second,back,local);
                require(table.find("| BA | 20 |")!=Text::npos && table.find("| 40 |")!=Text::npos,
                        "missing paired results");
            }
            // Both builds in the second round still agree. Cross-round parity must also hold.
            for(auto build:{"sets","control"})
                back.at(build).at("speed").at("rows").at(0).at(6)=Text(64,'a');
            rejects([&]{(void)deep_orders(second,back,false);});
        }
        for(auto ru:{false,true}){
            const auto table=deep_pairs(first,second,ru);
            require(table.find("A → B")!=Text::npos && table.find("/48")!=Text::npos,"missing serving pair");
        }
        auto bad=first;
        bad["control"]["speed"]["rows"][5][3]=0.0;
        bad["control"]["speed"]["rows"][5][4]=0.0;
        rejects([&]{(void)deep_pairs(bad,second,false);});
        bad=second;
        bad["sets"]["quality"]["requests"][12]="";
        rejects([&]{(void)deep_pairs(first,bad,false);});
    }
    for(auto suite:{"speed","smoke","quality"}){
        for(auto key:{"requests","cached","rows","reason"}){
            auto bad=snapshots;
            auto& target=bad.at(Text(deep)).at("control").at(suite).at(key);
            if(Text(key)=="rows")target.at(2).at(6)=Text(64,'x');
            else target.erase(target.begin());
            rejects([&]{serving(models(),historic,bad);});
        }
    }
    {
        auto bad=snapshots;
        auto& row=bad.at(Text(deep)).at("sets").at("speed").at("rows").at(4);
        row.at(4)=row.at(3);
        rejects([&]{serving(models(),historic,bad);});
        bad=snapshots;
        bad.at(Text(deep)).erase("control");
        rejects([&]{serving(models(),historic,bad);});
    }
    for(auto key:{"requests","reason","rows","cached"}){
        auto bad=snapshots;
        auto& series=bad.at(Text(q4)).at("sets").at("speed").at(key);
        if(Text(key)=="rows")series.at(1).at(6)=Text(64,'f');
        else if(Text(key)=="requests")series.at(0)=Text(64,'0');
        else series.erase(series.begin());
        rejects([&]{serving(models(),historic,bad);});
    }
    for(auto key:{"reason","rows","cached","requests"}){
        auto bad=snapshots;
        auto& series=bad.at(Text(muse)).at("control").at("quality").at(key);
        if(Text(key)=="rows")series.at(1).at(7)=!series.at(1).at(7).get<bool>();
        else series.at(0)=nullptr;
        rejects([&]{serving(models(),historic,bad);});
    }
    const auto& run=snapshots.at(Text(q4)).at("sets").at("speed").at("rows");
    std::vector<double> rates;
    for(const auto& row:run)rates.push_back(319./(real(row.at(4))-real(row.at(3))));
    std::sort(rates.begin(),rates.end());
    const auto a3b=std::find_if(list.begin(),list.end(),[](auto& m){return m.id==q4;});
    require(a3b!=list.end() && rates.size()==20 &&
            fmt(a3b->pair.central())==fmt((rates[9]+rates[10])/2),"stale API median");
    auto i=std::find_if(list.begin(),list.end(),[](auto& m){return m.id==deep;});
    require(i!=list.end(),"missing DeepSeek");
    auto evidence=json(root()/"experiments/read-ahead/summary.json");
    const Json pick={{"qwen4-35b-a3b","line8"}};
    const auto fresh=trials(list,evidence,pick,"holdout","verify");
    const auto mixed=trials(list,evidence,pick,"holdout","repeat");
    const auto quick=trials(list,evidence,pick,"short","repeat");
    for(bool held:{true,false})for(bool ru:{true,false})for(bool narrow:{true,false}){
        const auto& rows=held?fresh:quick;
        const auto chart=experiment_chart(rows,held,ru,narrow);
        const auto comparison=trial_table(rows,ru);
        for(const auto& row:rows){
            const auto before=fmt(row.a,ru),after=fmt(row.b,ru);
            require(comparison.find("| "+before+" | "+after+" |")!=Text::npos,
                    "trial table changes the precision of the chart");
            if(narrow)
                require(chart.find(">"+before+" → "+after+"</text>")!=Text::npos,
                        "phone rates differ from the trial table");
            else
                require(chart.find(">"+before+"</text>")!=Text::npos &&
                        chart.find(">"+after+"</text>")!=Text::npos,
                        "desktop rates differ from the trial table");
        }
        require(chart.find(ru?"Две станции":"Two hosts")!=Text::npos &&
                chart.find(ru?"до и после":"before and after")!=Text::npos &&
                chart.find(held?(ru?"12 других задач":"12 new prompts"):
                                (ru?"320 токенов на ответ":"320 tokens per answer"))!=Text::npos &&
                chart.find(ru?"ток/с":"tok/s")!=Text::npos,
                "controlled chart must identify baseline, workload and rate");
    }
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
    for(const auto* suite:{&fresh,&quick,&mixed}){
        for(const auto& row:*suite)
            require(profile_table.find("| "+fmt(row.a)+" → "+fmt(row.b)+" |")!=Text::npos,
                    "model page has different rates from the trial table");
    }
    for(auto line:{"Tuning · 320","Other prompts · mixed","Other prompts · fresh","First token, ms","Faster prompts","Answer checks"})
        require(profile_table.find(line)!=Text::npos,"missing model comparison");
    for(bool ru:{false,true}){
        for(const auto model:{q4,uncensored}){
            const auto controls=qwen_controls(list,evidence,model,ru);
            const Json choice={{Text(model),model==q4?"line8":"size3"}};
            const auto baseline=trials(list,evidence,choice,"short","repeat").at(0);
            const auto rates=" | "+fmt(baseline.a,ru)+" | "+fmt(baseline.b,ru)+" | ";
            require(controls.find(rates)!=Text::npos,"control and chart rates differ");
            require(std::count(controls.begin(),controls.end(),'\n')==5,"incomplete control table");
        }
    }
    rejects([&]{qwen_controls(list,evidence,glm,false);});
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
    check_promotion(runs);
    const auto record=json(model_dir(glm54)/"measurements.json");
    const auto new_model=glm54_api(record);
    require(!new_model.single && new_model.pair.samples.size()==20 && new_model.checks.has_value(),
            "missing paired GLM-5.4");
    const auto full=add_glm54(list);
    require(full.size()==9 && std::is_sorted(full.begin(),full.end(),[](auto& a,auto& b){
        return a.pair.central()>b.pair.central();
    }),"rank GLM-5.4 by measured speed");
    for(bool ru:{false,true})for(bool small:{false,true}){
        const auto badge=ru?">Архив</text>":">Archived</text>";
        for(auto render:{overview,response_chart}){
            const auto body=render(full,ru,small);
            constexpr View name=">GLM-5.4</text>";
            const auto row=body.find(name);
            const auto marker=body.find(badge);
            require(row!=Text::npos && marker!=Text::npos && marker>row && body.rfind(badge)==marker &&
                    body.find("</text>",row+name.size())==body.find("</text>",marker),
                    "archive the GLM-5.4 row exactly once");
            require(render(list,ru,small).find(badge)==Text::npos,"unexpected archive label");
        }
    }
    rejects([&]{add_glm54(full);});
    for(int fault=0;fault<14;++fault){
        auto bad=record;
        auto& answers=bad.at("sets");
        auto& top=answers.at("speed").at("rows").at(0);
        switch(fault){
            case 0: top[2]=319;break;
            case 1: top[3]=top[4];break;
            case 2: top[8]=81;break;
            case 3: top[6]="";break;
            case 4: top[0]="another";break;
            case 5: answers.at("quality").at("rows").erase(47);break;
            case 6: answers["quality"]["rows"][4][7]=nullptr;break;
            case 7: answers["speed"]["requests"][9]=Text(64,'b');break;
            case 8: answers["smoke"]["cached"][2]=1048577;break;
            case 9: bad["context"]=11111;break;
            case 10: bad["settings"]["set"]="unknown";break;
            case 11: bad["settings"]["draft"]=10;break;
            case 12: bad["settings"]["kv"]="q4_0";break;
            case 13: bad["settings"]["upload"]="check";break;
        }
        rejects([&]{glm54_api(bad);});
    }
    const auto drafts=json(root()/"experiments/read-ahead/price/drafts.json");
    require(run_totals(runs,pick,false).find("A3B")!=Text::npos,"missing response totals");
    require(!draft_counts(list,drafts,runs.at("runs")).empty(),"missing draft counts");
    {
        auto wrong=drafts;
        wrong["sources"]["qwen38-flash-next-q4"]["width-default"]="fast-width-default-short-forward-1";
        rejects([&]{draft_counts(list,wrong,runs.at("runs"));});
        auto changed=runs.at("runs");
        changed["quality-width-default-short-forward-2"]["rows"][0][4]=500.0;
        require(draft_counts(list,drafts,runs.at("runs"))==draft_counts(list,drafts,changed),
                "independent rerun changed the first draft timing");
    }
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
    {
        Json specs={{"comparisons",Json::array()}},stats=specs;
        auto pair=[&](const Words& first,const Words& last){
            specs["comparisons"].push_back({{"stage","reload"},{"before",first},{"after",last}});
            auto n=first.size()*20;
            stats["comparisons"].push_back({{"stage","reload"},{"model",q4},{"suite","short"},
                {"from","base"},{"to","line8"},{"n",n},{"matched",n},{"wins",n/2},
                {"control",{{"median",100.0},{"pooled",110.0}}},
                {"candidate",{{"median",98.0},{"pooled",111.1}}},{"delta_pct",1.0}});
        };
        pair({"a"},{"b"});pair({"d"},{"c"});
        rejects([&]{reloads(list,specs,stats,false);});
        pair({"a","d"},{"b","c"});
        auto view=reloads(list,specs,stats,false);
        require(view.find("100.00 → 98.00 (-2.00%)")!=Text::npos &&
                view.find("110.00 → 111.10 (+1.00%)")!=Text::npos &&
                view.find("20/40 | 40/40")!=Text::npos,"separate pooled and median deltas");
        require(reloads(list,specs,stats,true).find("98,00 (-2,00%)")!=Text::npos,"reload punctuation");
        specs["comparisons"][2]["after"][1]="b";
        rejects([&]{reloads(list,specs,stats,false);});
    }
    auto f=focus(*i);
    const auto results_page=read_file(root()/"RESULTS.md");
    for(const auto& model:full){
        auto doc=read_file(model_dir(model.id)/"README.md");
        const auto value=fmt(model.pair.central());
        const auto marker=model.id==deep?"api-snapshot":"profile";
        const auto left=doc.find("<!-- "+Text(marker)+" -->");
        const auto right=doc.find("<!-- /"+Text(marker)+" -->");
        require(left<right && right!=Text::npos,"missing serving summary");
        const auto block=doc.substr(left,right-left);
        const auto rate="**"+value+(model.id==deep?" tok/s** median":" tok/s median**");
        require(block.find(rate)!=Text::npos,"model page has a different API median");
        if(model.id==deep){
            auto deep_summary=block;
            const auto asset=deep_summary.find("(../../experiments/verified-drafts/api/deepseek-v41-flash.json)");
            require(asset!=Text::npos,"missing current deployment link");
            deep_summary.erase(asset+1,6);
            deep_summary.replace(0,Text("<!-- api-snapshot -->").size(),"<!-- deepseek -->");
            require(results_page.find(deep_summary+"<!-- /deepseek -->")!=Text::npos,
                    "different DeepSeek deployment summaries");
        }
        for(bool ru:{false,true}){
            const auto directory=read_file(root()/(ru?"MODELS.ru.md":"MODELS.md"));
            const auto row="["+Text(model.name)+"](models/"+Text(model.id)+"/) · "+model.window()+
                           " | **"+fmt(model.pair.central(),ru)+"** |";
            if(model.id==glm54){
                auto archive=read_file(root()/(ru?"ARCHIVE.ru.md":"ARCHIVE.md"));
                require(directory.find(row)==Text::npos && archive.find("models/glm54-pair/")!=Text::npos &&
                        archive.find(fmt(model.pair.central(),ru))!=Text::npos,"missing archived GLM API");
            }else require(directory.find(row)!=Text::npos,"model index uses a different median");
        }
    }
    for(bool ru:{false,true}){
        auto results=read_file(root()/(ru?"RESULTS.ru.md":"RESULTS.md"));auto page=table(list,ru);
        for(bool narrow:{false,true}){
            auto chart=overview(list,ru,narrow),ds=detail(*i,f,ru,narrow);
            const auto timing=response_chart(list,ru,narrow);
            require(timing.find(ru?"Медиана API":"API median")!=Text::npos &&
                    results.find("assets/read-ahead-")==Text::npos,"separate engine tests from API medians");
            size_t timing_cursor=0;
            require(results.find(trim(page))!=Text::npos,"Results numbers differ from the model table");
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
                if(auto k=task_speeds().find(m.name);k!=task_speeds().end()){
                    const auto old=fmt(k->second.before,ru),now=fmt(k->second.after,ru);
                    require(row.find(">"+now+"</text>")!=Text::npos && row.find(old+"</text>")!=Text::npos &&
                            page.find(old+" → **"+now+"**")!=Text::npos,"missing mixed throughput");
                }else require(row.find(ru?"Нет сравнения":"No paired study")!=Text::npos,
                               "unmeasured mixed throughput");
                auto line="["+Text(m.name)+"](models/"+Text(m.id)+"/) · "+m.window()+" | "+one+
                          " | **"+pair+"** | "+gain(m,ru)+" |";
                require(page.find(line)!=Text::npos,"main table does not match the chart row");
                const auto at=timing.find(">"+Text(m.name)+"</text>",timing_cursor);
                require(at!=Text::npos,"missing model in API timing table");
                const auto until=n+1==list.size()?timing.size():
                    timing.find(">"+Text(list.at(n+1).name)+"</text>",at+1);
                require(until!=Text::npos&&until>at,"unexpected API timing row order");
                const auto t=timing.substr(at,until-at);
                std::vector<double> completion;
                for(const auto& sample:m.pair.samples)completion.push_back(sample.last);
                require(t.find(">"+pair+"</text>")!=Text::npos && t.find(one+"</text>")!=Text::npos &&
                        t.find(">"+gain(m,ru)+"</text>")!=Text::npos &&
                        t.find(fixed(m.pair.first_ms(),0)+(ru?" мс":" ms")+"</text>")!=Text::npos &&
                        t.find(fmt(median(completion),ru)+(ru?" с":" s")+"</text>")!=Text::npos,
                        "API speeds, gains or timings differ across charts");
                timing_cursor=until;
                cursor=end;
            }
            require(ds.find(ru?"Медиана 20 ответов":"Median of 20 answers")!=Text::npos&&
                    ds.find(ru?"общее время генерации":"total decode time")!=Text::npos,
                    "label median and aggregate separately");
            for(double value : {i->pair.central(),i->pair.pooled(),f.code,f.prose})
                require(ds.find(fmt(value,ru))!=Text::npos,"missing DeepSeek summary rate");
            Text tail=narrow?"-small":"";if(ru)tail+="-ru";
            for(auto& [stem,pic]:std::array<std::pair<Text,Text>,3>{{
                    {"throughput"+tail,chart},{"api-latency"+tail,timing},{"deepseek-1214"+tail,ds}}}){
                auto path=current_asset(results,stem);
                require(read_file(root()/path)==pic,"chart differs from "+path+" generated "+fingerprint(stem,pic));
                require(path==fingerprint(stem,pic),"old cache key");
            }
        }
        require(page.find(big)==Text::npos&&page.find(mini)==Text::npos,"retired models in table");
    }
});}
