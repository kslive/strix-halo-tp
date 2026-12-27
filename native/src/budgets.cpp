// MiniMax numerical records are retained for offline reproduction. No model is downloaded.
#include "lab.hpp"
namespace st::lab {
namespace {
void interval(const Json& row){
    auto start=number(row,"first"),end=number(row,"last");
    require(num(row,"tokens")==320&&getstr(row,"finish")=="length"&&num(row,"chars")&&!num(row,"reason_chars")
            &&start>0&&start<end&&end<=number(row,"seconds")&&std::abs(319/(end-start)-number(row,"rate"))<.0001,
            "inconsistent MiniMax speed sample");
}
void budget_report(const Json& data,const Suite& suite,std::ostream& out){
    auto& rows=data.at("speed");
    require(labels(rows)==ordered_tasks(),"unexpected budget speed order");
    for(auto& row:rows){
        interval(row);
        require(!num(row,"reasoning_budget")&&str(row.at("effort"))=="low"&&
                number(row,"first")==number(row,"visible"),"wrong MiniMax budget");
    }
    out<<"Fixed length, budget 0  "<<summary(rows.get_ref<const Json::array_t&>()).dump()<<'\n';
    for(u32 budget:{0,128}){
        auto& requests=data.at("budget_"+std::to_string(budget));
        auto tasks=suite.tasks("minimax","budget",budget);tasks.erase(tasks.begin());
        require(labels(requests)==tasks&&requests.size()==27,"unexpected budget cases");
        std::vector<double> seconds,visible;
        std::array<unsigned,4> groups{};
        out<<"Budget "<<budget<<"   controls";
        for(size_t i=0;i<tasks.size();++i){
            auto& task=tasks[i];auto& row=requests.at(i);
            auto body=suite.spec("test","minimax",task,budget).at("body");
            require(getstr(row,"effort")=="low"&&getstr(body,"reasoning_effort")=="low"&&
                    num(row,"reasoning_budget")==budget&&num(body,"reasoning_budget_tokens")==budget,"budget template");
            require(num(row,"tokens")&&num(row,"tokens")<=num(row,"limit")&&num(row,"limit")==num(body,"max_tokens"),
                    "invalid response length");
            auto t=number(row,"first"),v=number(row,"visible"),e=number(row,"last"),s=number(row,"seconds");
            require(t>0&&t<=v&&v<=e&&e<=s&&getstr(row,"finish")== (task=="tool"?"tool_calls":"stop")&&
                    (num(row,"chars")||task=="tool")&&(budget||!num(row,"reason_chars")),"bad response");
            bool ok=flag(row,"valid");
            if(i<3)out<<"  "<<task<<"="<<(ok?"yes":"no");
            else{groups[(i-3)/6]+=ok;visible.push_back(v);seconds.push_back(s);}
        }
        out<<"  strict "<<std::accumulate(groups.begin(),groups.end(),0)<<"/24  groups";
        for(unsigned n:groups)out<<" "<<n;
        out<<"  median visible "<<f(median(visible),3)<<" s  end "<<f(median(seconds),3)<<" s\n";
    }
}
double watts(const Json& sensors,double seconds,bool repeat){
    length(sensors,2);require(seconds>0,"invalid time range");
    double total=0;
    for(auto& sensor:sensors){
        auto hz=num(sensor,"samples")/seconds,w=number(sensor,"watts_apu");
        require(hz>(repeat?3:2.8)&&hz<(repeat?5:5.5)&&w>(repeat?0:1)&&w<225,"insufficient telemetry");
        total+=w;
    }
    return total;
}
void draft_report(const Json& data,const Suite& suite,const Text& page,std::ostream& out){
    Words tasks={"calc","tool","schema","ctx_620"};
    for(auto& key:keys(suite.checks))tasks.push_back(key);
    std::array<std::vector<bool>,2> passed;
    std::array<std::vector<double>,2> rates;
    std::array<double,2> energy{};
    for(size_t i=0;i<2;++i){
        Text key=i?"dflash2":"dspark",label=i?"DFlash2 BF16":"DSpark Q8_0";u64 n=i?4:2;
        auto& run=data.at(key);auto& speed=run.at("speed");
        require(getstr(run,"draft")=="draft-"+key&&num(run,"proposals")==n&&labels(speed)==ordered_tasks(),"wrong draft run");
        for(auto& row:speed){
            interval(row);require(num(row,"n")==320&&number(row,"first")==number(row,"visible"),"draft response");
        }
        auto& checks=run.at("checks");
        require(labels(checks)==tasks,"bad draft control order");
        for(auto& row:checks){
            require(!num(row,"reason_chars")&&num(row,"tokens")&&num(row,"tokens")<=num(row,"limit"),"bad draft control");
            passed[i].push_back(flag(row,"valid"));
        }
        auto& sensors=run.at("telemetry");auto& rails=sensors.at("usb4_bytes");length(rails,2);
        double seconds=sum(field(speed,"seconds")),power=watts(sensors.at("sensors"),seconds,false);
        energy[i]=power*seconds/6400;
        double traffic=add(count(rails[0]),count(rails[1]))/1073741824.;
        rates[i]=field(speed);
        Text line="| "+label+" | "+std::to_string(n)+" | "+f(median(rates[i]))+" | "+f(harmonic(rates[i]))+
            " | "+f(median(field(speed,"first")))+" s | "+f(seconds,1)+" s | "+f(power,0)+" W | "+f(energy[i])+
            " | "+f(traffic)+" GiB |";
        has(page,line);out<<line<<'\n';
    }
    require(passed[0]==passed[1]&&std::count(passed[0].begin()+4,passed[0].end(),true)==10,"different draft verdicts");
    size_t wins=0;for(size_t i=0;i<20;++i)wins+=rates[0][i]>rates[1][i];
    require(wins==19,"draft wins");
    auto delta=f(gain(median(rates[1]),median(rates[0])))+"%",saving=f(-gain(energy[1],energy[0]))+"%";
    has(page,delta);has(page,saving);
    out<<"DSpark faster on "<<wins<<"/20, median +"<<delta<<", energy per token -"<<saving<<'\n';
}
void target_report(const Json& data,const Json& earlier,const Suite& suite,std::ostream& out){
    auto& pairs=data.at("pairs");
    Json settings={{"context",1000000},{"max_tokens",320},{"reasoning_budget",0},{"reasoning_effort","low"},
                   {"k","q4_0"},{"v","q4_0"},{"dspark_max",2}};
    require(same_json(data.at("settings"),settings)&&labels(pairs)==ordered_tasks()&&labels(earlier)==labels(pairs),
            "mismatched target and draft configurations");
    unsigned matches=0;
    for(size_t i=0;i<pairs.size();++i){
        auto& pair=pairs.at(i);
        require(num(pair,"prompt")>0&&num(pair,"prompt")<1000&&flag(pair,"same_dspark_text_as_first_run")&&
                num(pair.at("dspark"),"chars")==num(earlier.at(i),"chars"),"draft replay differs");
        matches+=flag(pair,"same_digest");
    }
    for(Text key:{"target","dspark"}){
        std::vector<Json> speed;double seconds=0;
        for(auto& pair:pairs){
            auto& r=pair.at(key);
            interval(r);seconds+=number(r,"seconds");speed.push_back(r);
            if(key=="dspark")require(num(r,"accepted")<=num(r,"proposed")&&num(r,"accepted")<320,"bad draft acceptance");
        }
        auto s=summary(speed);
        double energy=watts(data.at("telemetry").at(key),seconds,true)*seconds/6400;
        out<<key<<" median "<<f(number(s,"median"))<<"  pooled "<<f(number(s,"pooled"))
           <<"  first "<<f(1000*number(s,"ttft"),1)<<" ms  total "<<f(seconds,1)<<" s  "<<f(energy)<<" J/token\n";
    }
    auto& controls=data.at("dspark_checks");
    auto expected=suite.tasks("minimax","quality",128);expected.erase(expected.begin());
    require(labels(controls)==expected&&controls.size()==48,"repeat controls");
    for(u64 group=0;group<2;++group){
        unsigned passed=0;
        for(size_t i=0;i<24;++i){
            auto& r=controls.at(i+group*24);
            require(num(r,"requested_budget")==group*128&&num(r,"tokens")&&
                    number(r,"visible")>0&&number(r,"visible")<=number(r,"seconds"),"repeat response");
            passed+=flag(r,"valid");
        }
        out<<"DSpark repeat at budget "<<group*128<<" passed "<<passed<<"/24\n";
    }
    out<<"Matching output digests "<<matches<<" of 20\n";
    for(View name:{"Code","Prose","All"}){
        std::vector<double> a,b;
        u64 accepted=0,proposed=0,wins=0;
        for(auto& pair:pairs){
            auto task=str(pair.at("task"));
            bool code=one_of(task,{"py_cache","go_pool","rust_csv","ts_queue"});
            require(code||one_of(task,{"en_sky","en_shop","en_city","ru_rail","en_clock","ru_weather"}),"unknown task");
            if(name!="All"&&code!=(name=="Code"))continue;
            auto& r=pair.at("dspark");
            a.push_back(number(pair.at("target"),"rate"));b.push_back(number(r,"rate"));
            accepted=add(accepted,num(r,"accepted"));proposed=add(proposed,num(r,"proposed"));wins+=a.back()<b.back();
        }
        double x=harmonic(a),y=harmonic(b);require(proposed,"no proposals");
        out<<name<<" pooled "<<f(x)<<" to "<<f(y)<<" ("<<f(gain(x,y))<<"%), accepted "<<accepted<<"/"<<proposed
           <<" ("<<f(100.*accepted/proposed)<<"%), faster "<<wins<<"/"<<a.size()<<'\n';
    }
}
}
void budgets(std::ostream& out){
    Suite suite;
    auto drafts=read(mini,"drafts.json");
    budget_report(read(mini,"budget.json"),suite,out);
    draft_report(drafts,suite,guide(mini),out);
    target_report(read(mini,"target.json"),drafts.at("dspark").at("speed"),suite,out);
}
}
