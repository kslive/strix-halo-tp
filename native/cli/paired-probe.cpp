// SPDX-License-Identifier: MIT
#include "../../experiments/block-schedule/sampling.hpp"

int profile_tests(){
    Suite suite;
    unsigned n=0;
    for(auto fam:{"qwen","muse","glm","deepseek"}){
        for(auto seed:{1u,902u,100000u}){
            for(auto name:{"warm","ledger","edit_py","tool","batch","array","tools","schema","spot_04",
                           "rename","py_cache","en_sky","migration","reason","extended_ru_weather"}){
                auto test=fixed_task(suite,"example",fam,name,seed);
                const auto& original=test.spec.at("body");
                for(char mode: {'T','G','O','R','D','L','M','H'}){
                    Json spec=test.spec;
                    sample_mode(spec,mode,seed,Text(name)=="warm");
                    require(spec.at("server_temperature")== (mode!='G'),"invalid wire flags");
                    const auto& data=spec.at("body");
                    require(data.at("messages")==original.at("messages") && data.at("model")==original.at("model"),
                            "inconsistent messages");
                    require(data.at("stream")==true && data.contains("tools")==original.contains("tools"),"tool lost");
                    require(data.contains("temperature")==(mode=='G') && data.contains("seed")==(mode=='R'),"incorrect mode");
                    if(mode=='R')require(data.at("seed")==7919+seed,"incorrect seed");
                    if(mode=='G')require(data.at("temperature")==0,"unexpected sampling");
                    if(mode=='O'){
                        require(!data.contains("chat_template_kwargs") && !data.contains("tool_choice") &&
                                !data.contains("reasoning_effort") && !data.contains("reasoning_budget_tokens"),"unexpected override");
                        require(data.at("max_tokens")== (Text(name)=="warm"?count(original.at("max_tokens")):2048),"output capacity mismatch");
                    }
                    if(mode=='D'||mode=='L'||mode=='M'||mode=='H'){
                        const auto& kw=data.at("chat_template_kwargs");
                        require(kw.at("enable_thinking")== (mode!='D'),"incorrect thinking flag");
                        require(kw.size()==(mode=='D'?1:2),"invalid properties");
                        if(mode!='D')require(kw.at("reasoning_effort")==
                            (mode=='L'?"low":mode=='M'?"medium":"high"),"invalid level");
                        require(!data.contains("tool_choice")&&!data.contains("reasoning_effort")&&
                                !data.contains("reasoning_budget_tokens"),"SDK override");
                        require(data.at("max_tokens")== (Text(name)=="warm"?count(original.at("max_tokens")):2048),"SDK capacity mismatch");
                    }
                    ++n;
                }
            }
        }
    }
    std::cout<<n<<" facts checked\n";
    return 0;
}

int main(int argc,char** argv){
    if(argc==2&&Text(argv[1])=="--check")return profile_tests();
    try{
        require(argc>=6,"paired-probe PORT MODEL FAMILY SET TASK...");
        const auto port=parse_port(argv[1]); const Text model=argv[2],family=argv[3];
        const unsigned seed=integer(argv[4],100000);
        require(seed>0,"set index must be positive");
        Suite suite;
        for(int i=5;i<argc;i++){
            Text task=argv[i];
            require(task.size()>2 && task[1]=='_', "missing sampling code");
            auto test=fixed_task(suite,model,family,task.substr(2),seed);
            sample_mode(test.spec,task[0],seed,task.substr(2)=="warm");
            if(!port)fail("invalid port");
            Text payload;
            auto resp=request(test.spec,port,model,[&](View bytes){payload+=bytes;});
            auto row=resp.stream.summarize(test.spec,resp.seconds);
            // Inter-event timing is a diagnostic only, never rank it as decode speed.
            row["event_rate"]=row.at("rate");row.erase("rate");
            row["task"]=task;row["mode"]=Text(1,task[0]);
            row["valid"]=test.valid(resp.stream);row["type"]=test.group;
            row["request_hash"]=sha256(test.spec.at("body").dump());
            enrich(row,resp,payload);
            row["decode_rate"]=row.at("server").at("predicted_per_second");
            std::cout<<row.dump()<<std::endl;
        }
        return 0;
    }catch(const std::exception&ex){std::cerr<<"probe failed: "<<ex.what()<<'\n';return 2;}
}
