#include "../../experiments/verified-edits/transfer.hpp"
#include "../../experiments/verified-drafts/requests.hpp"
// SPDX-License-Identifier: MIT
#include "../../experiments/verified-edits/plot.hpp"
using namespace st;
int main(){
    return command([]{
        auto runs=json(root()/"experiments/verified-edits/edits.json");
        const auto all=edits::study(runs);
        require(all.size()>=2,"missing variant");
        for(bool ru:{false,true}){
            for(bool phone:{false,true}){
                const auto chart=edits::chart(all,ru,phone);
                require(chart.starts_with("<svg")&&chart.ends_with("</svg>\n"),"edit chart");
                for(const auto& entry:all){
                    require(chart.find(entry.mode)!=Text::npos,"missing mode");
                    for(auto row:{0U,3U}){
                        const auto speed=entry.rows.at(row).rate();
                        require(speed>0&&chart.find(edits::decimal(speed,2,ru))!=Text::npos,"missing rate");
                    }
                    require(chart.find(edits::duration(entry.total,ru))!=Text::npos,"missing duration");
                }
            }
            const auto body=edits::summary(all,ru)+edits::details(all,ru)+edits::tools(all,ru)+edits::spans(all,ru);
            for(const auto& entry:all)require(body.find(entry.mode)!=Text::npos,"missing mode");
            for(const auto& row:all[0].rows)require(body.find(row.task)!=Text::npos,"missing task");
        }
        const auto other=json(root()/"experiments/verified-edits/transfer.json");
        const auto batch=edits::check_short(other);
        Suite suite;
        for(const auto& row:batch[0]){
            const auto body=fixed_task(suite,"glm54-pair","glm",row.task,1287).spec.at("body");
            require(body.at("temperature")==0&&sha256(body.dump())==row.request,"changed short request");
        }
        for(bool ru:{false,true}){
            const auto md=edits::short_report(other,ru);
            for(const auto& row:batch[0]){
                require(md.find(row.task)!=Text::npos,"missing task");
            }
        }
        unsigned refused=0;
        for(size_t i=0;i<batch[1].size();++i){
            for(unsigned k=0;k<18;++k){
                auto bad=other;
                auto& row=bad[1]["tests"][i];
                switch(k){
                    case 0:row["task"]="broken";break;
                    case 1:row["nt"]=0;break;
                    case 2:row["cached"]=300000;break;
                    case 3:row["request"]="missing";break;
                    case 4:row["response"]="invalid";break;
                    case 5:row["wall_us"]=0;break;
                    case 6:row["first_us"]=600000001;break;
                    case 7:row["last_us"]=0;break;
                    case 8:row["passed"]=0;break;
                    case 9:row["prompt"]=40000;break;
                    case 10:row["accepted"]=8000;break;
                    case 11:row["from_input"]=100000;break;
                    case 12:row["offered"]=9999999;break;
                    case 13:row["regions"]=9000;break;
                    case 14:row["proposed"]=9999999;break;
                    case 15:row["text"]="";break;
                    case 16:bad[0]["seed"]=1286;break;
                    case 17:bad[1]["mode"]="off";break;
                }
                rejects([&]{(void)edits::check_short(bad);});
                ++refused;
            }
        }
        std::cout<<batch[0].size()<<" short requests, "<<refused<<" bad records refused\n";
        unsigned count_bad=0;
        for(size_t i=0;i<runs.size();++i){
            for(unsigned k=0;k<39;++k){
                auto input=runs;
                auto& v=input.at(i);
                auto& q=v.at("tests").at(0);
                auto& t=q.at("turns").at(0);
                switch(k){
                    case 0:input=nullptr;break;
                    case 1:v["mode"]="draft";break;
                    case 2:v["seed"]=12938;break;
                    case 3:v["unexpected"]=false;break;
                    case 4:q["task"]="other";break;
                    case 5:q["invalid"]=4;break;
                    case 6:q["loops"]=42;break;
                    case 7:q["wall_us"]=2;break;
                    case 8:q["passed"]=42;break;
                    case 9:t["tokens"]=95;break;
                    case 10:t["request"]="a";break;
                    case 11:t["response"]=Text(64,'x');break;
                    case 12:t["nt"]=3289;break;
                    case 13:t["nt"]=-1;break;
                    case 14:t["prompt"]=32212254;break;
                    case 15:t["first_us"]=2.2;break;
                    case 16:t["last_us"]=1;break;
                    case 17:t["wall_us"]=8636666666ULL;break;
                    case 18:t["prefill_us"]=-1;break;
                    case 19:t["decode_us"]="300";break;
                    case 20:t["accepted"]=9999;break;
                    case 21:t["proposed"]=9999999;break;
                    case 22:t["from_input"]=9999;break;
                    case 23:t["offered"]=9999999;break;
                    case 24:t["regions"]=100000;break;
                    case 25:t["request"]=Text(64,'e');break;
                    case 26:t["prompt"]=1;break;
                    case 27:q.at("turns").erase(0);break;
                    case 28:v.at("tests").erase(1);break;
                    case 29:input.push_back(v);break;
                    case 30:input=Json::array({input.at(0)});break;
                    case 31:t["last_us"]=0;break;
                    case 32:t["regions"]=0;t["offered"]=5;break;
                    case 33:v["seed"]=UINT64_MAX;break;
                    case 34:t["spans"]=nullptr;break;
                    case 35:t["spans"]=Json::array({Json::array({8,9})});break;
                    case 36:t["spans"]=Json::array({Json::array({7,7})});break;
                    case 37:t["spans"]=Json::array({Json::array({2048,12})});break;
                    case 38:t["spans"].push_back(Json::array({10,8}));break;
                }
                rejects([&]{(void)edits::study(input);});
                ++count_bad;
            }
        }
        std::cout<<all.size()<<" runs, rejected "<<count_bad<<" corrupt records\n";
    });
}
