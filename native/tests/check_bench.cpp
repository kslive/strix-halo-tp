#include "bench.hpp"
using namespace st;
int main(){return command([]{
    Suite suite;
    std::set<Text> prompts;
    for(auto& [key,v]:suite.checks.items()){
        require(prompts.insert(str(v.at("prompt"))).second,"duplicate prompt");
        auto answer=v.at("answer");Text expected=str(v.at("format"))=="raw"?str(answer):answer.dump();
        Stream s;s.done=true;s.finish="stop";s.content=expected;
        require(suite.grade(key,s).value()&&suite.grade("think_"+key,s).value(),"exact answer rejected");
        s.content="extra "+expected;require(!suite.grade(key,s).value(),"prefixed answer");
        s.content.clear();require(!suite.grade(key,s).value(),"empty answer");
        s.content=expected;s.finish="length";require(!suite.grade(key,s).value(),"truncated answer");
    }
    require(!strict_json("true",1)&&!strict_json("1.0",1)&&!strict_json(R"({"code":"abc","code":"LD8","seats":9})",{{"code","LD8"},{"seats",9}}),"coercion");
    require(strict_json(R"({"b":1,"a":[0,1]})",{{"a",Json::array({0,1})},{"b",1}}),"key order");
    auto tasks=suite.tasks("qwen","q397",128);
    require(tasks.size()==76&&tasks[0]=="warm"&&tasks[21]=="tool"&&tasks[26]=="ctx_620"&&tasks[27]=="ctx_620"&&tasks[28]=="spot_01"&&tasks[75]=="think_spot_24","397B suite");
    for(size_t i=1;i<=10;++i)require(tasks[i]==tasks[21-i],"paired task order");
    require(suite.tasks("muse","speed",0).size()==11&&suite.tasks("minimax","budget",128).size()==28,"suite size");
    for(auto family:{"qwen","glm","muse","deepseek"}){
        auto b=suite.spec("test",family,"think_spot_01",128).at("body");
        require(count(b.at("max_tokens"))==1024&&!b.contains("reasoning_budget_tokens")&&
                b.at("chat_template_kwargs").at("enable_thinking").get<bool>(),"reasoning settings");
        auto speed=suite.tasks(family,"speed",0);
        require(speed.size()==(View(family)=="muse"?11:21),"speed length");
        for(auto& task:speed){
            auto spec=suite.spec("test",family,task,0);auto body=spec.at("body");
            require(body.at("stream_options").at("include_usage").get<bool>()&&body.at("stream").get<bool>()&&
                    count(body.at("max_tokens"))==(task=="warm"?26:320),"speed settings");
        }
    }
    for(unsigned budget:{0u,128u}){
        for(auto& [task,limit]:std::map<Text,u64>{{"warm",128},{"tool",768},{"calc",1024},{"spot_01",1024},{"py_cache",320}}){
            auto body=suite.spec("test","minimax",task,budget).at("body");
            require(count(body.at("reasoning_budget_tokens"))==budget&&count(body.at("max_tokens"))==limit&&
                    getstr(body,"reasoning_effort")=="low","MiniMax direct budget");
        }
        require(!suite.spec("test","minimax","think_spot_01",budget).at("body").contains("reasoning_budget_tokens"),"MiniMax reasoning");
    }
    rejects([&]{suite.tasks("other","quality",0);});rejects([&]{suite.tasks("minimax","speed",1);});
    rejects([&]{suite.tasks("glm","q397",0);});rejects([&]{suite.tasks("qwen","budget",128);});
    rejects([&]{suite.spec("test","minimax","py_cache",128,true);});
});}
