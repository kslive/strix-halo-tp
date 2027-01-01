// SPDX-License-Identifier: MIT
#include "../../experiments/sampled-rows/chart.hpp"
#include "../../experiments/sampled-rows/paired.hpp"
using namespace st;
int main(){return command([]{
    const auto list=sampled_rows::load();
    require(list.size()<=4,"unexpected profiles");
    const auto base=root()/"experiments/sampled-rows";
    for(const auto& item:list){
        const Text file=item.id+".json";
        const auto paired=json(base/"sampling"/file);
        const auto live=json(base/"live"/file);
        const auto old=json(base/"results"/file);
        const auto extra=base/"depth"/file;
        const auto depth=fs::exists(extra)?json(extra):Json(nullptr);
        require(item.fixed_rng.at("paired")==true && item.fixed_rng.at("all").at("same_response")==52 &&
                item.independent.at("all").count==52 && item.greedy_count>=56,
                "unexpected suite size");
        size_t open=0,hits=0,capped=0;
        for(const auto& block:paired.at("runs"))for(const auto& sample:block.at("samples")){
            const auto& base=sample.at("base");
            if(sample.at("group")=="free"){
                ++open;
                if(base.at("finish")=="length"){
                    require(count(base.at("tokens"))==2048,"cap should match the request");
                    ++capped;
                }
            }else if(base.at("ok")==true)++hits;
        }
        require(open==4 && hits==item.measured_passes && capped==item.open_caps,
                "open responses must have separate counts");
        auto alter=[&](auto edit){
            auto a=paired,b=live,c=old;
            edit(a,b,c);
            rejects([&]{(void)sampled_rows::verify(a,b,c,depth);});
        };
        alter([](auto& p,auto&,auto&){p["runs"][1]["initial"]=0;});
        alter([](auto& p,auto& w,auto&){
            for(auto* data:{&p,&w})for(auto& sample:(*data)["runs"][0]["samples"])
                if(sample.at("task")=="D_ts_queue")sample["group"]="tool";
        });
        alter([](auto& p,auto&,auto&){
            for(auto& run:p["runs"])for(auto& sample:run["samples"])
                if(sample.at("group")=="free")for(auto key:{"base","patch"}){
                    sample[key]["finish"]="length";
                    sample[key]["tokens"]=2047;
                }
        });
        alter([](auto&,auto& w,auto&){w["alias"]="different";});
        alter([](auto&,auto& w,auto&){w["runs"][0]["initial"]=1097;});
        alter([](auto&,auto& w,auto&){w["runs"][1]["samples"].erase(0);});
        alter([](auto&,auto& w,auto&){w["runs"][1]["samples"][1]["prompt"]=0;});
        alter([](auto&,auto& w,auto&){w["runs"][0]["samples"][0]["request"]="";});
        alter([](auto&,auto& w,auto&){w["runs"][0]["samples"][0]["patch"]["tokens"]=0;});
        alter([](auto&,auto& w,auto&){
            for(auto& row:w["runs"][0]["samples"])if(row.at("task")=="R_array")
                row["patch"]["reason"]=Text(64,'b');
        });
        alter([](auto&,auto&,auto& c){c["runs"][0]["samples"][0]["base"]["sha256"]="";});
    }
    for(unsigned j:{0u,1u}){
        const auto tasks=sampled_rows::edit_plan(j);
        require(tasks.size()==72 && tasks[0].first==12019+113*32*j && tasks[0].second=="D_patch" &&
                tasks[36].first==12019+113*(31+32*j) && tasks[36].second=="D_rename",
                "unexpected edit order");
        for(const auto& item:list){
            auto path=base/"edits"/(item.id+"-"+std::to_string(j)+".json");
            if(!fs::exists(path))continue;
            const auto source=json(path);
            const auto alias=str(source.at("alias"));
            auto check=[&](auto change){
                auto altered=source;
                change(altered);
                rejects([&]{(void)sampled_rows::followup(altered,alias,j);});
            };
            check([](Json& d){d["exercises"][0]["seed"]=1;});
            check([](Json& d){d["exercises"][1]["request"]=Text(64,'f');});
            check([](Json& d){d["exercises"][1]["patch"]["tokens"]=0;});
            check([](Json& d){d["exercises"][1]["patch"]["ok"]=0;});
            check([](Json& d){d["exercises"][1]["patch"]["text"]="";});
            check([](Json& d){d["exercises"][2]["group"]="tool";});
            check([](Json& d){d["exercises"].erase(0);});
            check([](Json& d){d["exercises"][0].swap(d["exercises"][36]);});
            check([](Json& d){d["round"]=4;});
            check([](Json& d){d["alias"]="different";});
        }
    }
    rejects([]{(void)sampled_rows::edit_plan(2);});
    (void)sampled_rows::checks(list,false);
    {
        using sampled_rows::Form;
        using sampled_rows::classify_edit;
        const Text object=R"({"n":1})";
        Json result={{"sha256",sha256(object)},{"finish","stop"},{"ok",true},{"calls",0}};
        require(classify_edit(object,result)==Form::raw,"plain edit");
        result["ok"]=false;
        rejects([&]{(void)classify_edit(object,result);});
        result["sha256"]=sha256("```json\n"+object+"\n```");
        require(classify_edit(object,result)==Form::fenced,"JSON code block");
        result["ok"]=true;
        rejects([&]{(void)classify_edit(object,result);});
        result["ok"]=false;
        result["sha256"]=sha256("```\n"+object+"\n```");
        require(classify_edit(object,result)==Form::fenced,"plain code block");
        result["calls"]=1;
        rejects([&]{(void)classify_edit(object,result);});
        result["sha256"]=sha256("```json\n"+object+"\n``");
        require(classify_edit(object,result)==Form::other,"missing marker");
        result["sha256"]=sha256(" "+object);
        require(classify_edit(object,result)==Form::other,"unexpected whitespace");
    }
    for(const auto& item:list)for(const auto& [task,g]:sampled_rows::formats(item)){
        for(size_t j=0;j<2;++j)require(g.n==g.raw[j]+g.fenced[j]+g.other[j],
                                        "format counts for "+task);
    }

    for(const auto& model:list){
        const auto source=json(base/"paired"/(model.id+".json"));
        const auto alias=str(source.at("edits").at("alias"));
        auto verify=[&](const Json& data){return sampled_rows::matched_edits(data,alias);};
        require(verify(source).at("all").same==72,"missing shared starts");
        auto invalid=[&](auto mutate){
            auto d=source;
            mutate(d);
            rejects([&]{(void)verify(d);});
        };
        invalid([](auto& d){d["starts"][1]["sequence"]=7141;});
        invalid([](auto& d){d["starts"][0]["trial"]=Text(64,'0');});
        invalid([](auto& d){d["starts"][0]["control"]=d["starts"][1]["control"];});
        invalid([](auto& d){d["starts"].erase(1);});
        invalid([](auto& d){d["edits"]["exercises"][3]["patch"]["sha256"]=Text(64,'0');});
        invalid([](auto& d){d["edits"]["exercises"][7]["patch"]["cached"]=100000;});
        invalid([](auto& d){d["edits"]["round"]=1;});
        const auto z=sampled_rows::distinct_calls(model);
        require(z.all.n==196 && z.all.good[0]+z.all.fixed==z.all.good[1]+z.all.lost &&
                z.groups==174 && z.max_count==9 && z.lo<=z.hi,"invalid pooled counts");
        require(z.orders[0].matched+z.orders[1].matched==z.all.matched,"wrong matched totals");
    }
    {
        using strix_distinct::Observation;
        Observation one{Text(64,'a'),"tool",{true,false},false,0};
        Observation two{Text(64,'b'),"test",{false,true},false,1};
        const auto z=strix_distinct::compare({one,one,two});
        require(z.all.good[0]==2 && z.all.good[1]==1 && z.groups==2 && z.mean[0]==z.mean[1] &&
                z.groups_fixed==1 && z.groups_lost==1,"wrong weight for repeat");
        rejects([&]{(void)strix_distinct::compare({});});
        two.exact=true;
        rejects([&]{(void)strix_distinct::compare({two});});
        two.exact=false;two.order=2;
        rejects([&]{(void)strix_distinct::compare({two});});
        two.order=0;two.input=one.input;
        rejects([&]{(void)strix_distinct::compare({one,two});});
    }
    for(bool ru:{false,true}){
        for(bool phone:{false,true}){
            const auto body=sampled_rows::chart(list,ru,phone);
            require(body.starts_with("<svg") && body.find("TP2")!=Text::npos &&
                    body.find("52")!=Text::npos && body.find("script")==Text::npos,"unexpected sampling chart");
            for(const auto& item:list){
                require(body.find(item.model)!=Text::npos,"missing model");
                require(body.find(std::to_string(item.measured_passes)+"/48</text>")!=Text::npos &&
                        body.find(std::to_string(item.open_caps)+"/4</text>")!=Text::npos,
                        "chart is missing a graded count or length limit");
            }
            auto impossible=list;
            impossible.front().open_caps=5;
            rejects([&]{(void)sampled_rows::chart(impossible,ru,phone);});
            impossible=list;
            impossible.front().fixed_rng["bootstrap_95"]["wall_change_pct"]={1.0,-1.0};
            rejects([&]{(void)sampled_rows::chart(impossible,ru,phone);});
        }
        require(sampled_rows::paired(list,ru).find("72/72")!=Text::npos,"missing paired edits");
        const auto combined=sampled_rows::pooled(list,ru);
        require(combined.find("196")!=Text::npos,"missing independent totals");
        auto text=sampled_rows::table(list,ru);
        require(text.find("52/52")!=Text::npos && text.find("D · BA")!=Text::npos,"missing results");
    }
});}
