#include "bench.hpp"
using namespace st;
int main(){return command([]{
    Suite suite;
    {
        const auto all=suite.plan("glm54-pair","glm","api",0);
        for(const auto name:{"glm54-probe","glm54-boot","glm54-repeat"}){
            auto part=suite.plan("glm54-pair","glm",name,0);
            const Words boot{"warm","tool","schema","caps"};
            const Words probe{"warm","py_cache","en_sky","ts_queue","ru_rail","tool","schema",
                              "calc","caps","spot_04","spot_17","think_spot_01"};
            auto mirror=probe;
            mirror.insert(mirror.begin()+5,{"ru_rail","ts_queue","en_sky","py_cache"});
            Words names;
            for(auto& q:part){
                require(std::count(all.begin(),all.end(),q)>=1,"not an API request");
                names.push_back(str(q.at("task")));
            }
            if(View(name)=="glm54-repeat"){
                require(part.size()==16,"repeat run length");
                for(size_t i=1;i<=4;++i)require(part.at(i)==part.at(9-i),"different repeated bodies");
            }
            const auto& expected=View(name)=="glm54-repeat"?mirror:(View(name)=="glm54-probe"?probe:boot);
            require(names==expected,"unexpected GLM-5.4 order");
            rejects([&]{suite.plan("glm54-pair","glm",name,1);});
            rejects([&]{suite.plan("other","glm",name,0);});
            rejects([&]{suite.plan("glm54-pair","qwen",name,0);});
        }
    }
    for(const View family:{"glm","muse","qwen","deepseek"}){
        auto api=suite.plan("trial",family,"api",0);
        require(api.size()==(family=="muse"?63U:73U),"incomplete API retest");
        size_t pos=0;
        for(const auto part:{"speed","smoke","quality"}){
            auto rows=suite.plan("trial",family,part,0);
            require(api.front()==rows.front(),"unexpected warm-up");
            for(size_t i=1;i<rows.size();++i)
                require(api.at(++pos)==rows.at(i),"API requests differ");
        }
        require(pos+1==api.size(),"unexpected trailing requests");
    }
    rejects([&]{suite.plan("trial","glm","api",1);});
    rejects([&]{suite.plan("trial","minimax","api",0);});
    for(const View family:{"qwen","glm","muse"}){
        auto forward=suite.plan("trial",family,"cross-forward",0);
        auto reverse=suite.plan("trial",family,"cross-reverse",0);
        require(forward.size()==13 && reverse.size()==forward.size() &&
                forward[0]==suite.spec("trial",family,"warm",0),"bad cross warm-up");
        std::reverse(reverse.begin()+1,reverse.end());
        require(forward==reverse,"bad cross order");
        auto other=suite.plan("trial","deepseek","holdout-forward",0);
        for(size_t i=1;i<forward.size();++i){
            const auto& body=forward[i].at("body");
            require(body.at("max_tokens")==1024 && body.at("temperature")==0 &&
                    body.at("messages")==other[i].at("body").at("messages") &&
                    forward[i].at("task")==other[i].at("task"),"changed cross prompts");
        }
    }
    rejects([&]{suite.plan("trial","qwen","cross-forward",1);});
    rejects([&]{suite.plan("trial","deepseek","cross-reverse",0);});
    {
        const auto probes=suite.plan("deepseek-v41-flash","deepseek","edges",0);
        require(probes.size()==72,"edge probes");
        const std::array<unsigned,4> lengths{1,2,6,7},seeds{104729,1,7,87654321};
        for(size_t i=0;i<probes.size();++i){
            const auto& x=probes[i];
            const auto& b=x.at("body");
            const size_t j=i<64?(i%16)/2:i-64;
            require(str(x.at("task"))==(j%2?"en_sky":"spot_01") &&
                    count(b.at("max_tokens"))==lengths[j/2],"wrong edge task");
            require((i<64 && i%2) ? real(b.at("temperature"))==1&&!x.contains("server_temperature") :
                    !b.contains("temperature")&&x.at("server_temperature").get<bool>(),"edge temperature");
            require(i>=64 ? !b.contains("seed") : count(b.at("seed"))==seeds[i/16],"edge seed");
        }
        rejects([&]{suite.plan("deepseek-v41-flash","qwen","edges",0);});
        rejects([&]{suite.plan("deepseek-v41-flash","deepseek","edges",1);});
    }
    for(const Text prefix:{"holdout-","short-"}) {
        const auto forward=suite.plan("deepseek-v41-flash","deepseek",prefix+"forward",0);
        const auto reverse=suite.plan("deepseek-v41-flash","deepseek",prefix+"reverse",0);
        const bool held=prefix=="holdout-";
        require(forward.size()==(held?13:11) && forward.size()==reverse.size() &&
                forward[0]==reverse[0] && forward[0].at("task")=="warm","bad trial order");
        auto live=forward;
        sampled_plan(live,"server",std::nullopt);
        for(auto& q:live){
            auto& body=q.at("body");
            require(!body.contains("seed")&&!body.contains("temperature"),"not using server defaults");
        }
        auto without=forward;
        for(auto& q:without){q.at("body").erase("temperature");q["server_temperature"]=true;}
        require(live==without,"modified other fields");
        live=forward;
        auto seeded=forward;
        sampled_plan(seeded,"server",104729);
        for(const auto& q:seeded){
            const auto& body=q.at("body");
            require(count(body.at("seed"))==104729&&!body.contains("temperature"),"wrong seed");
        }
        rejects([&]{ sampled_plan(seeded,"server",1); });
        rejects([&]{ sampled_plan(live,"invalid",1); });
        sampled_plan(live,"1",0u);
        for(const auto& q:live)require(count(q.at("body").at("seed"))==0 &&
                                       real(q.at("body").at("temperature"))==1,"wrong explicit temperature");
        Stream st;
        st.done=true;st.finish="stop";
        for(size_t i=1;i<forward.size();++i) {
            const auto& body=forward[i].at("body");
            require(body.size()==7 && body.at("temperature")==0 && body.at("stream")==true &&
                    body.at("chat_template_kwargs").at("enable_thinking")==false &&
                    count(body.at("max_tokens"))==(held?1024:320) &&
                    forward[i]==reverse[forward.size()-i],"trial settings changed");
            require(!suite.grade(str(forward[i].at("task")),st).has_value(),"speed is not a grade");
        }
        st.finish="length";st.content="example output";st.visible=st.first=0.123456789;
        st.last=14.123456789;
        st.usage={{"prompt_tokens",42},{"completion_tokens",held?1024:320}};
        const auto timed=suite.row(st,forward[1],15,true);
        const auto ordinary=suite.row(st,forward[1],15);
        require(timed.at("digest")==sha256(st.content) && !ordinary.contains("digest") &&
                !timed.contains("sha256") && !timed.contains("content") &&
                timed.at("first")==*st.first && ordinary.at("first")==0.12346 &&
                timed.dump().find(st.content)==Text::npos,"trial evidence mismatch");
        std::vector<Json> answers(forward.size()-1,timed);
        const u32 limit=held?1024:320;
        answers.front()["finish"]="stop";
        answers.front()["tokens"]=112;
        require(count(variable_summary(answers,limit).at("tokens"))==
                (answers.size()-1)*limit+112,"wrong sample length");
        rejects([&]{ summary(answers,limit); });
        answers.front()["finish"]="length";
        rejects([&]{ variable_summary(answers,limit); });
        answers.front()=timed;
        answers.pop_back();
        rejects([&]{ variable_summary(answers,limit); });
        std::array<Json,1> rows{timed};
        require(summary(rows,held?1024:320).at("count")==1,"missing trial");
        rejects([&]{summary(rows,held?320:1024);});
        rejects([&]{suite.plan("demo","deepseek",prefix+"forward",1);});
        rejects([&]{suite.plan("demo","qwen",prefix+"forward",0);});
    }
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
