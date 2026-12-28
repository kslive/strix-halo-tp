// Bind an ephemeral port on loopback. No engine or external network required.
#include "bench.hpp"
#include <arpa/inet.h>
#include <csignal>
#include <future>
#include <poll.h>
#include <sys/socket.h>
using namespace st;
namespace {
struct Server{
    Fd fd{::socket(AF_INET,SOCK_STREAM,0)};
    Port port;
    std::future<Text> exchange;
    explicit Server(Text response){
        sockaddr_in a{};a.sin_family=AF_INET;a.sin_addr.s_addr=htonl(INADDR_LOOPBACK);
        socklen_t len=sizeof a;
        syscheck(!::bind(fd.get(),reinterpret_cast<sockaddr*>(&a),len),"loopback bind");
        syscheck(!::listen(fd.get(),1),"loopback listen");
        syscheck(!::getsockname(fd.get(),reinterpret_cast<sockaddr*>(&a),&len),"loopback port");
        port=ntohs(a.sin_port);
        exchange=std::async(std::launch::async,[this,response]{
            pollfd f{fd.get(),POLLIN,0};require(::poll(&f,1,3000)>0,"loopback timeout");
            Fd client(::accept(fd.get(),nullptr,nullptr));
            timeval limit{3,0};syscheck(!::setsockopt(client.get(),SOL_SOCKET,SO_RCVTIMEO,&limit,sizeof limit),"timeout");
            Text raw;char buf[4096];
            for(;;){
                auto n=::read(client.get(),buf,sizeof buf);
                require(n>0&&raw.size()<65536,"truncated request");raw.append(buf,n);
                auto end=raw.find("\r\n\r\n");if(end==Text::npos)continue;
                auto pos=raw.find("Content-Length: ");
                if(pos==Text::npos)break;
                auto start=pos+16;auto size=integer(View(raw).substr(start,raw.find("\r\n",start)-start),65535);
                if(raw.size()>=end+4+size)break;
            }
            client.write(response);return raw;
        });
    }
};
Text stream(){
    return "data: {\"choices\":[{\"delta\":{\"reasoning_content\":\"why\"}}]}\n\n"
        "data: {\"choices\":[{\"delta\":{\"content\":\"44\"},\"finish_reason\":\"stop\"}],\"usage\":{\"completion_tokens\":4}}\r\n\r\n"
        "data: [DONE]\n\n";
}
Text ok(View data){return "HTTP/1.1 200 OK\r\nContent-Length: "+std::to_string(data.size())+"\r\n\r\n"+Text(data);}
}
int main(){return command([]{
    ::signal(SIGPIPE,SIG_IGN);
    syscheck(!::setenv("http_proxy","http://127.0.0.1:1",1)&&!::setenv("no_proxy","",1),"test proxy");
    auto bytes=stream();Text chunks="HTTP/1.1 200 OK\r\nTransfer-Encoding: chunked\r\n\r\n";
    for(char c:bytes){chunks+="1;fixture=1\r\n";chunks+=c;chunks+="\r\n";}
    chunks+="0\r\nTrace: ok\r\n\r\n";
    Suite suite;auto spec=suite.spec("unused","qwen","calc",128);
    for(auto& response:{ok(bytes),chunks,Text("HTTP/1.0 200 OK\r\n\r\n")+bytes}){
        Server server(response);Text upload;
        auto r=request(spec,server.port,"fixture",[&](View s){upload+=s;});
        auto input=server.exchange.get();
        require(input.starts_with("POST /v1/chat/completions HTTP/1.1\r\n")&&upload==bytes,"wire mismatch");
        auto body=parse_json(View(input).substr(input.find("\r\n\r\n")+4));
        require(getstr(body,"model")=="fixture"&&body.at("stream_options").at("include_usage").get<bool>(),"model or stream");
        auto row=suite.row(r.stream,spec,r.seconds);
        require(row.at("valid").get<bool>()&&count(row.at("reason_chars"))==3&&count(row.at("tokens"))==4,"client counters");
    }
    // Inspect the actual HTTP request after transport defaults are applied.
    for(unsigned mode=0;mode<6;++mode){
        std::array<Json,1> plan{spec};
        if(mode==0)plan[0].at("body").erase("temperature");
        if(mode==2)sampled_plan(plan,"server",std::nullopt);
        if(mode==3)sampled_plan(plan,"server",104729);
        if(mode==4)sampled_plan(plan,"1",104729);
        if(mode==5)sampled_plan(plan,"0",104729);
        Server server(ok(bytes));
        request(plan[0],server.port,"fixture");
        auto input=server.exchange.get();
        const auto body=parse_json(View(input).substr(input.find("\r\n\r\n")+4));
        require(!body.contains("server_temperature") && body.contains("seed")==bool(mode>=3),
                "envelope leaked or seed missing");
        if(mode>=3)require(count(body.at("seed"))==104729,"changed seed");
        if(mode==2||mode==3)require(!body.contains("temperature"),"transport forced a temperature");
        else require(real(body.at("temperature"))==(mode==4?1:0),"wrong temperature");
    }
    auto conflicting=spec;
    conflicting["server_temperature"]=true;
    bool caught=false;
    try{request(conflicting,parse_port("1"),"fixture");}
    catch(const std::runtime_error& e){caught=View(e.what())=="ambiguous temperature";}
    require(caught,"contradictory sampling options accepted");
    for(auto& bad:Words{"HTTP/1.1 302 Found\r\nLocation: /wrong\r\n\r\n",ok(bytes.substr(0,bytes.size()-14)),ok(bytes+"data: {}\n"),
                      "HTTP/1.1 200 OK\r\nContent-Length: 3\r\nTransfer-Encoding: chunked\r\n\r\n0\r\n\r\n",
                      "HTTP/1.1 200 OK\r\nTransfer-Encoding: chunked\r\n\r\n4\r\nab",
                      "HTTP/1.1 200 OK\r\nContent-Length: 3\r\n\r\nab",
                      "HTTP/1.1 200 OK\r\nContent-Encoding: gzip\r\n\r\n"+bytes}){
        Server server(bad);rejects([&]{request(spec,server.port,"fixture");});
    }
    Server idle(ok(R"({"phase":"idle","running":null,"queue":[],"active_model":"live","last_request_finished_at":9})"));
    auto [active,last]=idle_snapshot(idle.port);
    require(idle.exchange.get().starts_with("GET /status ")&&active=="live"&&count(last)==9,"idle status");
    Server busy(ok(R"({"phase":"idle","running":null,"queue":[1]})"));
    rejects([&]{idle_snapshot(busy.port);});
});}
