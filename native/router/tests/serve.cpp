#include "router.hpp"
#include <future>
using namespace station;
struct Received{
    unsigned status=0;
    Text body,encoding,retry;
    bool complete=false;
};
template<class P>void until(P f){
    auto end=now()+4s;
    while(!f()){require(now()<end,"condition timed out");std::this_thread::sleep_for(3ms);}
}
int main(){return command([]{
    ::signal(SIGPIPE,SIG_IGN);
    TempDir dir(fs::temp_directory_path());
    std::mutex lock;
    std::vector<u64> got;
    std::atomic<bool> idle=true;
    auto local=address("127.0.0.1",0);
    Listener mock(listen_tcp(local),64,[&](int fd){
        auto r=receive_request(fd,1u<<20,3s);
        if(r.target=="/ready")return reply(fd,200,Json{{"loaded",true}});
        if(r.target=="/slots")return reply(fd,200,Json::array({Json{{"is_processing",!idle}}}));
        if(r.target=="/v1/models")return reply(fd,200,Json{{"data",Json::array({Json{{"id","native"}}})}});
        auto obj=parse_json(r.body);
        require(r.target=="/v1/chat/completions"&&equals(obj,"model","native"),"wrong upstream body");
        auto seq=count(obj.at("seq"));
        {std::lock_guard guard(lock);got.push_back(seq);}
        if(seq==999){
            std::this_thread::sleep_for(220ms);return reply(fd,422,Json{{"error",{{"message","invalid"}}}});
        }
        if(seq==998)return reply(fd,302,Json::object());
        if(seq==997)return send_all(fd,response_head({429,"application/json","identity","21"}, {},2)+"{}",now()+1s);
        if(seq==996){std::this_thread::sleep_for(220ms);return reply(fd,200,Json{{"ok",true}});}
        if(seq==995){std::this_thread::sleep_for(220ms);return reply(fd,200,Json{{"ok",true}});}
        if(!equals(obj,"stream",true)){
            std::this_thread::sleep_for(50ms);return reply(fd,200,Json{{"ok",true},{"timings",{{"predicted_per_second",73}}}});
        }
        Words parts={"data: {\"choices\":[{\"delta\":{\"content\":\"","text\"}}]}\n\ndata: {\"timings\":{\"predicted_per_second\":47.5}}\n\ndata: [DO","NE]\r\n\r\n"};
        if(seq==700)parts.pop_back();
        size_t bytes=0;for(auto& part:parts)bytes+=part.size();
        send_all(fd,response_head({200,"text/event-stream",{},{}},{},bytes)+parts[0],now()+1s);
        std::this_thread::sleep_for(120ms);
        for(size_t i=1;i<parts.size();++i)send_all(fd,parts[i],now()+1s);
    });
    auto path=dir.path/"gpu";auto marker=dir.path/"gpu.router-active";
    auto ok=fs::exists("/usr/bin/true")?"/usr/bin/true":"/bin/true";
    Json model={{"name","Mock"},{"base_url","http://"+mock.bound().host()},{"upstream_model_pattern","(?i)NATIVE"},
        {"start",Words{ok}},{"health_path","/ready"},{"idle_path","/slots"},{"context_length",4096}};
    Json cfg={{"models",{{"local",model}}},{"lock_path",path.string()},{"stop",Words{ok}},{"max_queue",1},
        {"settle_seconds",0.001},{"settle_timeout",0.3},{"poll_seconds",0.005},{"sse_keepalive_seconds",0.035},
        {"io_timeout",2},{"queue_timeout",1.5},{"load_timeout",1}};
    auto r=std::make_shared<Router>(cfg);
    Listener api(listen_tcp(local),r->capacity(),[r](int fd){r->route(fd);});auto addr=api.bound();
    auto request=[addr](Text body){
        Received x;
        try{
            fetch(addr,"/v1/chat/completions",body,"*/*",now()+5s,4s,{
                [&](auto& info){x.status=info.status;x.encoding=info.encoding;x.retry=info.retry;},
                [&](View v){x.body+=v;},{}});
            x.complete=true;
        }catch(...){}
        return x;
    };
    auto ask=[&](int seq,bool stream){return request(Json{{"model","local"},{"seq",seq},{"stream",stream}}.dump());};
    auto enter=[&](int seq,bool stream){return std::async(std::launch::async,ask,seq,stream);};
    write_new(marker,"local\n");
    auto held=lock_file(path);require(try_lock(held.get()),"GPU lock");
    auto first=enter(1,true);
    until([&]{return equals(r->status(),"phase","waiting_for_gpu");});
    auto second=enter(2,false);until([&]{return r->has_waiters();});
    require(ask(3,false).status==429,"queue overflow");
    std::this_thread::sleep_for(135ms);
    {std::lock_guard guard(lock);require(got.empty(),"ignored GPU lock");}
    held=Fd();
    auto one=first.get(),two=second.get();
    require(one.complete&&one.status==200&&one.body.find(": keepalive\n\n")!=Text::npos&&
        one.body.find("\"content\":\"text\"")!=Text::npos&&one.body.ends_with("data: [DONE]\r\n\r\n"),"stream corrupted");
    require(two.complete&&two.status==200&&equals(parse_json(two.body),"ok",true),"nonstream");
    {std::lock_guard guard(lock);require(got==std::vector<u64>{1,2},"FIFO order");}
    require(!fs::exists(marker)&&equals(r->status()["last_generation"],"tok_s",73),"generation timing");
    auto rejected=ask(999,true);
    require(rejected.status==200&&rejected.complete&&rejected.body.find("422")!=Text::npos&&
        rejected.body.find("invalid")!=Text::npos&&rejected.body.find("[DONE]")==Text::npos,"early rejection");
    auto bad=ask(700,true);require(!bad.complete&&bad.status==200,"false success");
    require(ask(5,true).complete&&equals(r->status()["last_generation"],"tok_s",47.5),"recovery");
    require(ask(998,false).status==502,"redirect followed");
    auto busy=ask(997,false);
    require(busy.complete&&busy.status==429&&busy.retry=="21"&&busy.encoding=="identity","missing headers");
    require(ask(996,true).body.find("upstream_protocol")!=Text::npos,"late JSON");
    require(request("bad").status==400&&request("{\"model\":\"absent\"}").status==404,"invalid payload");
    auto names=probe(addr,"/v1/models",now()+3s);
    require(names&&equals(names->at("data").at(0),"context_length",4096),"model catalog");
    auto pending=enter(995,false);
    until([&]{return equals(r->status(),"phase","generating");});
    {
        auto c=connect_tcp(addr,now()+3s);
        Text raw=R"({"model":"local","seq":91,"stream":true})";
        send_all(c.get(),"POST /v1/chat/completions HTTP/1.1\r\nHost: localhost\r\nContent-Length: "+std::to_string(raw.size())+"\r\n\r\n"+raw,now()+3s);
        until([&]{return r->has_waiters();});
    }
    until([&]{return !r->has_waiters();});require(pending.get().complete,"first client lost");
    {std::lock_guard guard(lock);require(got.back()==995,"abandoned client ran");}
    write_new(marker,"unknown\n");require(ask(8,false).complete&&!fs::exists(marker),"stale marker");
    auto off=cfg;off.erase("stop");idle=false;
    auto other=std::make_shared<Router>(off);
    write_new(marker,"local\n");
    rejects([&]{other->reserve(Job("local"),{},[]{fail("unsafe admission");});});
    require(fs::exists(marker)&&equals(other->status(),"phase","recovery_required"),"unsafe recovery");
    idle=true;bool ran=false;
    other->reserve(Job("local"),{},[&]{ran=true;});
    require(ran&&!fs::exists(marker)&&equals(other->status(),"phase","idle"),"recovery not cleared");
    std::cout<<"fifo, streaming, JSON, busy, cancellation and recovery verified\n";
});}
