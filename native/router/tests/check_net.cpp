#include "ask.hpp"
using namespace station;
int main(){return command([]{
    ::signal(SIGPIPE,SIG_IGN);
    for(auto invalid:{"https://localhost","http://192.0.2.5","http://10.2.3.4:5","http://[fd00::1]",
                      "http://user@127.0.0.1",
                      "http://localhost:82/v1","http://[::]","http://localhost:0","http://[::1]:-1"})
        rejects([&]{endpoint(invalid);});
    for(auto valid:{"http://localhost:1234","http://127.0.0.1","http://[::1]:789"})
        require(endpoint(valid).internal(),"private URL");
    Ask a(R"({"messages":[{"text":"\ud800","model":"outside"}],"mo\u0064el" : "outside","stream": true})");
    require(a.stream&&a.id=="outside","model extraction");
    a.replace_id("new");
    require(a.raw==R"({"messages":[{"text":"\ud800","model":"outside"}],"mo\u0064el" : "new","stream": true})","raw tool data");
    for(auto raw:{R"({"model":123})",R"({"model":"a","model":"b"})",R"({"model":"a","stream":true,"stream":false})",
                  R"({"model":"a","inner":[1,]})",R"({"model":"\ud800"})",R"({"model":"ok","k":01})",R"({"model":"a"}a)",R"({"stream":true})"})
        rejects([&]{Ask bad(raw);});
    Text msg=R"({"model":"ок","data":[{},[],0.1,-3e+8,null,false,"emoji 💡","{\"x\":\"z\"}"],"stream":false})";
    Ask intact(msg);intact.replace_id("ок");require(!intact.stream&&intact.raw==msg,"unmodified request");
    auto addr=address("127.0.0.1",0);
    Listener listener(listen_tcp(addr),16,[](int fd){
        try{
            auto req=receive_request(fd,1024,1s);
            if(req.method=="GET")reply(fd,200,Json{{"ok",true}});
            else reply(fd,200,"application/json",req.body);
        }catch(const Fault& f){reply(fd,f.status,f.error());}
    });
    auto bound=listener.bound();
    require(probe(bound,"/status",now()+2s).value().at("ok").get<bool>(),"probe");
    Text back;
    fetch(bound,"/v1/chat/completions",msg,"*/*",now()+3s,2s,
          {[](auto& r){require(r.status==200,"bad status");},[&](View x){back+=x;},{}});
    require(back==msg,"payload changed");
    auto raw=[&](View suffix){
        auto fd=connect_tcp(bound,now()+1s);
        send_all(fd.get(),"POST /read HTTP/1.1\r\nHost: localhost\r\n"+Text(suffix),now()+2s);
        Text data;char buf[4096];
        for(;;){
            auto n=receive(fd.get(),buf,sizeof buf,now()+2s);
            if(!n)break;
            data.append(buf,size_t(n));
        }
        return data;
    };
    require(raw("Transfer-Encoding: chunked\r\n\r\n1\r\nx\r\n3\r\nyzy\r\n0\r\n\r\n").ends_with("xyzy"),"chunked");
    require(raw("Content-Length: 1025\r\n\r\n").starts_with("HTTP/1.1 413"),"oversize");
    require(raw("Content-Length: 2\r\nTransfer-Encoding: chunked\r\n\r\n").starts_with("HTTP/1.1 400"),"ambiguous");
    require(raw("\r\n").starts_with("HTTP/1.1 411"),"no length");
});}
