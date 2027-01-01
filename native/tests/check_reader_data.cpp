// SPDX-License-Identifier: MIT
#include "transfer_load.hpp"
#include "../../experiments/paired-rows/layout.hpp"
using namespace st;
namespace {
unsigned confirm_selection(const Json& report,const Json& evidence){
    const auto& groups=report.at("candidates");
    require(report.is_object() && report.size()==4 && report.at("schema")==1 &&
            report.at("alias")=="qwen-fast-pair" && groups.is_array() && groups.size()==3,
            "incomplete reader pilot");
    unsigned winner=0;
    u64 best=12001;
    std::set<u64> seen;
    for(const auto& item:groups){
        auto n=count(item.at("eighths"));
        require(item.size()==3 && (n==3 || n==5 || n==7) && seen.insert(n).second,
                "unexpected reader fraction");
        auto probe=[n](const Json& state,bool handoff,bool check){
            const auto part=16986931200ULL/8*n;
            const auto receipt=handoff?Json::array({144,144*((n+1)/2),part,16986931200ULL}):
                                        Json::array({0,0,0,0});
            require(state.size()==7 && state.at("counts")==receipt &&
                    count(state.at("checked"))==(check?part:0ULL) &&
                    count(state.at("requests"))==5 && count(state.at("correct"))<=5,
                    "invalid reader pilot data");
            auto t=real(state.at("ready"));
            require(t>=1 && t<600 && 0<count(state.at("load_ms")) && count(state.at("load_ms"))<=1000*t+160 &&
                    std::abs(t*10-std::round(t*10))<1e-8,"pilot timer");
            require(state.at("read").is_array() && state.at("read").size()==2 &&
                    count(state.at("read").at(0))>0 && count(state.at("read").at(1))>0,
                    "pilot disk reads");
            return u64(std::llround(t*10));
        };
        probe(item.at("diagnostic"),true,true);
        const auto& v=item.at("pairs");
        require(v.is_array() && v.size()==2,"pilot requires two pairs");
        u64 ticks=0;
        for(unsigned j:{0,1}){
            const auto& p=v.at(j);
            require(p.size()==4 && p.at("order")==Text(j?"AB":"BA") && count(p.at("seed"))==(j?8158:3699),
                    "wrong pilot order");
            probe(p.at("base"),false,false);
            ticks+=probe(p.at("trial"),true,false);
            require(p.at("base").at("correct")==p.at("trial").at("correct"),"pilot verdict drift");
        }
        if(n==strix_qrows::kEighths)
            require(item.at("diagnostic")==evidence.at("diagnostic"),"wrong transfer verification");
        if(ticks<best || (ticks==best && n<winner)){
            best=ticks;
            winner=static_cast<unsigned>(n);
        }
    }
    require(winner==count(report.at("selected")) && winner==strix_qrows::kEighths,"unexpected selected fraction");
    return winner;
}
void confirm_reverse(const Json& forward,const Json& reverse){
    require(reverse.is_object() && reverse.size()==5 && reverse.at("schema")==1 &&
            reverse.at("alias")=="qwen-fast-pair" && reverse.at("seed")==3699 &&
            reverse.at("order")=="BA","missing Q2 long-context control");
    const auto& rows=reverse.at("requests");
    require(forward.at("pairs")[0].at("seed")==3699 && rows.is_array() && rows.size()==7,
            "wrong long-context seed or task count");
    double total[2]{},first[2]{};
    for(size_t i=0;i<rows.size();++i){
        const auto& ab=forward.at("requests").at(28+i);
        const auto& ba=rows.at(i);
        require(ba.is_object() && ba.size()==5 && ab.at("pair")==1,"wrong replay structure");
        for(auto key:{"request","prompt","task"})require(ba.at(key)==ab.at(key),"wrong replay input");
        if(i>=5)require(count(ab.at("prompt"))==(i==5?36389:48814),"wrong long prompt");
        const auto task=str(ba.at("task"));
        const auto limit=count(ab.at("base").at("tokens"));
        drafts::verify_pair(ab.at("base"),ba.at("base"),limit,task);
        drafts::verify_pair(ba.at("base"),ba.at("trial"),limit,task);
        for(auto row:{&ab,&ba})for(unsigned side:{0,1}){
            const auto& response=row->at(side?"trial":"base");
            total[side]+=real(response.at("seconds"));
            if(i>=5)first[side]+=real(response.at("first"));
        }
    }
    require(total[1]<1.025*total[0] && first[1]<1.025*first[0],"long-context regression");
}
}
int main(){return command([]{
    const auto source=json(root()/"experiments/paired-rows/starts.json");
    const auto stats=relay::verify_qwen(source);
    const auto selection=json(root()/"experiments/paired-rows/selection.json");
    (void)confirm_selection(selection,source);
    for(auto key:{"schema","alias","candidates","selected"}){
        auto v=selection;v.erase(key);
        rejects([&]{(void)confirm_selection(v,source);});
    }
    for(auto key:{"counts","checked","ready","read","load_ms","correct","requests"}){
        auto v=selection;v["candidates"][1]["pairs"][0]["trial"][key]=nullptr;
        rejects([&]{(void)confirm_selection(v,source);});
    }
    const auto reverse=json(root()/"experiments/paired-rows/depth-ba.json");
    confirm_reverse(source,reverse);
    for(auto key:{"seed","alias","schema","order","requests"}){
        auto r=reverse;
        r.erase(key);
        rejects([&]{confirm_reverse(source,r);});
    }
    for(auto key:{"request","prompt","task","base","trial"}){
        auto r=reverse;
        r["requests"][5][key]=reverse["requests"][2][key];
        rejects([&]{confirm_reverse(source,r);});
    }
    auto stale=reverse;
    stale["requests"][6]["trial"]["first"]=9999;
    rejects([&]{confirm_reverse(source,stale);});
    constexpr auto part=strix_qrows::kEighths;
    require(stats.qwen && !stats.striped && stats.pairs.size()==8 && stats.all.n==93 &&
            stats.primary.n==56 && stats.share==part && stats.messages==144*((part+1)/2) &&
            stats.bytes==16986931200ULL/8*part,"wrong Q2 coverage");
    const auto spread=relay::stability(stats);
    require(spread.omit_low>0 && spread.omit_high<100 && spread.high>=spread.low,"Q2 sensitivity");
    for(bool ru:{false,true}){
        auto table=relay::table(stats,ru);
        require(table.find("SSD 1")!=Text::npos && table.find("AB")!=Text::npos &&
                table.find("BA")!=Text::npos,"missing Qwen load table");
        for(bool phone:{false,true}){
            const auto svg=relay::chart(stats,ru,phone);
            require(svg.find("Qwen3.8 Flash Q2")!=Text::npos && svg.find("DeepSeek")==Text::npos &&
                    svg.find("GLM-5.3")==Text::npos,"mixed launch labels");
        }
    }
    auto bad=[&](auto act){
        auto d=source;act(d);
        require(d!=source,"unchanged negative control");
        rejects([&]{(void)relay::verify_qwen(d);});
    };
    bad([](Json& d){d["schema"]=2;});
    bad([](Json& d){d["eighths"]=8;});
    bad([](Json& d){d["alias"]="qwen-quality-pair";});
    bad([](Json& d){d["diagnostic"]["checked"]=0;});
    bad([](Json& d){d["diagnostic"]["counts"][1]=0;});
    bad([](Json& d){d["pairs"][1]["order"]="AB";});
    bad([](Json& d){d["pairs"][1]["seed"]=d["pairs"][0]["seed"];});
    bad([](Json& d){d["pairs"][0]["base"]["counts"][1]=1;});
    bad([](Json& d){d["pairs"][0]["trial"]["checked"]=512;});
    bad([](Json& d){d["pairs"][0]["trial"]["read"][1]=0;});
    bad([](Json& d){d["pairs"][0]["trial"]["ready"]=1.37;});
    bad([](Json& d){d["pairs"][0]["trial"]["load_ms"]=600000;});
    bad([](Json& d){d["pairs"][0]["trial"]["correct"]=44;});
    bad([](Json& d){d["pairs"][2]["trial"]["counts"][3]=1;});
    bad([](Json& d){d["pairs"][7]["trial"]["counts"][0]=143;});
    bad([](Json& d){d["pairs"][6]["trial"]["counts"][2]=0;});
    bad([](Json& d){d["pairs"].erase(1);});
    bad([](Json& d){d["requests"].erase(0);});
    bad([](Json& d){d["requests"][0]["request"]=Text(64,'a');});
    bad([](Json& d){d["requests"][63]["pair"]=1;});
    bad([](Json& d){d["requests"][83]["trial"]["cached"]=1;});
    bad([](Json& d){d["requests"][82]["trial"]["reason"]=Text(64,'b');});
    bad([](Json& d){d["requests"][92]["trial"]["sha256"]=Text(64,'c');});
    bad([](Json& d){d["requests"][14]["base"]["ok"]=nullptr;});
    bad([](Json& d){d["requests"][7]["base"]["first"]=-1;});
});}
