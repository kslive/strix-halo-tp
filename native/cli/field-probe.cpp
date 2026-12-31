// SPDX-License-Identifier: MIT
#include "../../experiments/verified-drafts/requests.hpp"
#include "../../experiments/field-transfer/heldout.hpp"
#include "../../experiments/field-transfer/series.hpp"
namespace {
Test heldout_task(View model,View family,Text task,unsigned seed){
    const auto key=task.substr(5);
    require(one_of(key,{"rust","cmake","ordered","config","selected","schema"}),"invalid transformation key");
    auto [src,dest]=heldout::sample(key,seed,41);
    const bool structured=key=="ordered"||key=="selected";
    auto body=settings(family,false,0);
    body["messages"]=Json::array({{{"role","user"},{"content",src}}});
    body["temperature"]=0.0;body["max_tokens"]=2048;body["model"]=model;
    body["cache_prompt"]=false;
    body["stream"]=true;body["stream_options"]={{"include_usage",true}};
    return {{{"task",task},{"body",body}},structured?"structured":"code",
        [structured,goal=dest](const Stream&s){
            if(!s.done||s.finish!="stop"||!s.calls.empty())return false;
            if(structured)return strict_json(trim(s.content),parse_json(goal));
            return trim(s.content)==goal;
        }};
}
void check_holdout(){
    unsigned count=0;
    for(const Text name:{"rust","cmake","ordered","config","selected","schema"}){
        for(const unsigned seed:{2u,5961u,7251u,100000u}){
            const auto t=heldout_task("deepseek41-q2-pair","deepseek","form_"+name,seed);
            const auto e=heldout::sample(name,seed,41);
            require(!e.first.empty()&&!e.second.empty()&&e.first.find(e.second)==Text::npos,"unexpected full output in input");
            const auto &b=t.spec.at("body");
            require(b.at("temperature")==0&&b.at("max_tokens")==2048&&b.at("cache_prompt")==false&&
                    b.at("messages").size()==1&&b.at("messages").at(0).at("content")==e.first,"body");
            Stream m;
            m.finish="stop";m.content=e.second;
            require(!t.valid(m),"partial");
            m.done=true;
            require(t.valid(m),"correct transformation");
            m.finish="length";require(!t.valid(m),"truncated");
            m.finish="stop";m.content=heldout::sample(name,seed+1,41).second;
            require(!t.valid(m),"stale input");
            if(name=="selected"){
                const auto comma=e.second.rfind(',');
                require(comma!=Text::npos,"expected several selected entries");
                m.content=e.second.substr(0,comma)+"]";
            }else m.content=heldout::sample(name,seed,40).second;
            require(!t.valid(m),"missing entry");
            if(name=="selected")m.content=e.second.substr(0,e.second.size()-1)+",1]";
            else m.content=heldout::sample(name,seed,42).second;
            require(!t.valid(m),"extra entry");
            ++count;
        }
    }
    std::cout<<count<<" transformation fixtures passed\n";
}


Test field_case(const Suite& suite, View model,View family,Text task,unsigned seed){
    require((family=="deepseek"&&one_of(model,{"deepseek41-q2-pair","deepseek-v41-flash"}))||
            (family=="glm"&&one_of(model,{"glm-pair","glm53-flash"})),"unsupported profile");
    if(task.starts_with("form_"))return heldout_task(model,family,task,seed);
    require(one_of(task,{"warm","flagged","tools","exclude","en_sky","ts_queue"}),"unexpected case");
    return fixed_task(suite,model,family,task,seed);
}
}
int main(int argc,char** argv){
    try{
        if(argc==2&&Text(argv[1])=="--check"){check_holdout();return 0;}
        if(argc==2&&Text(argv[1])=="--check-requests"){
            Suite suite;
            field_transfer::verify_inputs(false,[&](View model,View family,Text task,unsigned seed){
                if(task.starts_with("form_"))return field_case(suite,model,family,task,seed).spec.at("body");
                return fixed_task(suite,model,family,task,seed).spec.at("body");
            });
            return 0;
        }
        if(argc>=6&&Text(argv[1])=="--plan"){
            const unsigned seed=integer(argv[2],100000);const Text model=argv[3],family=argv[4];
            Suite suite;
            for(int i=5;i<argc;++i){
                auto t=field_case(suite,model,family,argv[i],seed);
                std::cout<<argv[i]<<" "<<sha256(t.spec.at("body").dump())<<" "<<t.spec.at("body").at("max_tokens")<<'\n';
            }
            return 0;
        }
        require(argc>=6,"field-probe PORT MODEL FAMILY SEED TASK...");
        const auto port=parse_port(argv[1]); const Text model=argv[2],family=argv[3];
        const unsigned seed=integer(argv[4],100000);
        Suite suite;
        for(int i=5;i<argc;i++){
            Text task=argv[i];
            auto test=field_case(suite,model,family,task,seed);
            if(!port)fail("invalid port");
            Text payload;
            auto resp=request(test.spec,port,model,[&](View bytes){payload+=bytes;});
            auto row=resp.stream.summarize(test.spec,resp.seconds);
            // Inter-event timing is a diagnostic only, never rank it as decode speed.
            row["event_rate"]=row.at("rate");row.erase("rate");
            row["valid"]=test.valid(resp.stream);row["type"]=test.group;
            row["request_hash"]=sha256(test.spec.at("body").dump());
            enrich(row,resp,payload);
            row["decode_rate"]=row.at("server").at("predicted_per_second");
            std::cout<<row.dump()<<std::endl;
        }
    }catch(const std::exception&ex){std::cerr<<"probe failed: "<<ex.what()<<'\n';return 2;}
}
