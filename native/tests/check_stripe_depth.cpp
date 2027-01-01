// SPDX-License-Identifier: MIT
#include "transfer_load.hpp"
#include "pages.hpp"
#include "../../experiments/verified-drafts/requests.hpp"

using namespace st;
namespace {
struct Times {
    double seconds[2]{};
    double first[2]{};
    size_t passed=0;
};
using Summary=std::array<Times,3>;
Summary verify_depth(const Json& forward,const Json& reverse){
    require(reverse.is_object() && reverse.size()==5 && reverse.at("schema")==1 &&
            reverse.at("alias")=="glm-pair" && reverse.at("seed")==3767 && reverse.at("order")=="BA",
            "expected the reverse GLM replay");
    const auto& replay=reverse.at("requests");
    const Words names{"think_spot_01","sample","reason","extended_go_pool",
                      "extended_ru_weather","archive","deep"};
    require(replay.is_array() && replay.size()==names.size() &&
            forward.is_array() && forward.size()>=28+names.size(),"incomplete seven-request replay");
    Summary out{};
    Suite suite;
    for(size_t i=0;i<names.size();++i){
        const auto& first=forward.at(28+i);
        const auto& next=replay.at(i);
        const auto& name=names[i];
        const auto test=fixed_task(suite,"glm-pair","glm",name,3767U);
        const auto& body=test.spec.at("body");
        require(first.at("pair")==1 && first.size()==6 && next.is_object() && next.size()==5 &&
                first.at("task")==name && first.at("request")==sha256(body.dump()) &&
                count(first.at("prompt"))>0,"invalid original request");
        if(i>=5)require(count(first.at("prompt"))==(i==5?27288u:36856u),"changed long input");
        for(auto key:{"request","task","prompt"})
            require(first.at(key)==next.at(key),"mismatched replay inputs");
        const auto limit=count(body.at("max_tokens"));
        drafts::verify_pair(first.at("base"),next.at("base"),limit,name);
        for(size_t k=0;k<2;++k){
            const auto& pair=k==0?first:next;
            drafts::verify_pair(pair.at("base"),pair.at("trial"),limit,name);
            for(size_t row:{k,size_t(2)}){
                if(pair.at("base").at("ok").get<bool>())++out[row].passed;
                for(size_t which=0;which<2;++which){
                    const auto& response=pair.at(which==0?"base":"trial");
                    out[row].seconds[which]+=real(response.at("seconds"));
                    if(i>=5)out[row].first[which]+=real(response.at("first"));
                }
            }
        }
    }
    return out;
}
void verify_docs(const Summary& data,const Text& body,bool ru){
    using st::pages::fmt;
    for(size_t i=0;i<data.size();++i){
        const auto& x=data[i];
        const Text order=i==0?"AB":i==1?"BA":ru?"Оба":"Both";
        const Text row="| "+order+" | "+fmt(x.seconds[0],ru)+" | "+fmt(x.seconds[1],ru)+
                " | "+fmt(x.first[0],ru)+" | "+fmt(x.first[1],ru)+" | "+std::to_string(x.passed)+
                (i==2?"/14 |":"/7 |");
        const auto p=body.find(row);
        require(p!=Text::npos && p==body.rfind(row),"missing or ambiguous long test row "+order);
    }
}
}
int main(){
    return command([]{
        const auto path=root()/"experiments/striped-load";
        const auto starts=json(path/"starts.json");
        require(starts.at("alias")=="glm-pair" && starts.at("pairs").at(0).at("order")=="AB" &&
                starts.at("pairs").at(0).at("seed")==3767,"expected the original AB pair");
        const auto& a=starts.at("requests");
        const auto b=json(path/"depth-ba.json");
        const auto data=verify_depth(a,b);
        for(bool ru:{false,true}){
            const auto body=read_file(path/(ru?"README.ru.md":"README.md"));
            verify_docs(data,body,ru);
            auto bad=data;
            bad[0].seconds[0]+=2;
            rejects([&]{verify_docs(bad,body,ru);});
        }
        auto reject=[&](auto modify){
            Json sample=b;
            modify(sample);
            rejects([&]{(void)verify_depth(a,sample);});
        };
        reject([](auto& t){t["seed"]=3766;});
        reject([](auto& t){t["order"]="AB";});
        reject([](auto& t){t["alias"]="other";});
        reject([](auto& t){t["requests"][5]["prompt"]=1;});
        reject([](auto& t){t["requests"][0]["body"]="";});
        reject([](auto& t){t["requests"][2]["base"]["sha256"]=Text(64,'x');});
        reject([](auto& t){t["requests"][1]["trial"]["reason"]=Text(64,'x');});
        reject([](auto& t){t["requests"][3]["trial"]["calls"]=10000;});
        reject([](auto& t){t["requests"][4]["trial"]["first"]=-1;});
        reject([](auto& t){t["requests"][6]["trial"]["cached"]=1;});
        reject([](auto& t){t["requests"].erase(0);});
        reject([](auto& t){
            for(auto key:{"base","trial"})t["requests"][6][key]["sha256"]=Text(64,'f');
        });
    });
}
