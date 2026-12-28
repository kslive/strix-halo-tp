// curl decodes chunked transfer coding. Callbacks see the body with HTTP framing removed.
#include "stream.hpp"
#include <curl/curl.h>
namespace st {
namespace {
constexpr size_t response_limit=128u<<20;
struct Connection{
    HttpHeaders headers;
    std::function<void(View,double)> receiver;
    Clock::time_point start;
    std::exception_ptr error;
    size_t bytes=0;
    template<bool header> static size_t callback(char* data,size_t n,size_t units,void* context)noexcept{
        auto& c=*static_cast<Connection*>(context);
        try{
            View chunk(data,mul(n,units));
            if constexpr(header)c.headers.line(chunk);
            else{
                require(c.headers.success,"unexpected HTTP response");
                c.bytes=add(c.bytes,chunk.size());require(c.bytes<=response_limit,"response too large");
                c.receiver(chunk,elapsed(c.start));
            }
            return chunk.size();
        }catch(...){c.error=std::current_exception();return 0;}
    }
};
struct Headers{
    curl_slist* first=nullptr;
    ~Headers(){curl_slist_free_all(first);}
    void add(const char* item){
        auto* p=curl_slist_append(first,item);require(p,"HTTP header allocation");first=p;
    }
};
double exchange_local(Port port,const Text& body,std::function<void(View,double)> receive){
    static const auto initialized=curl_global_init(CURL_GLOBAL_DEFAULT);
    require(initialized==CURLE_OK&&port>0&&body.size()<(32u<<20),"invalid local request");
    Headers h;Connection c;c.receiver=std::move(receive);
    std::unique_ptr<CURL,decltype(&curl_easy_cleanup)> client(curl_easy_init(),curl_easy_cleanup);
    require(client!=nullptr,"HTTP client unavailable");
    auto set=[&](CURLoption key,auto value){require(curl_easy_setopt(client.get(),key,value)==CURLE_OK,"HTTP option");};
    bool post=!body.empty();
    Text url="http://127.0.0.1:"+std::to_string(port)+(post?"/v1/chat/completions":"/status");
    set(CURLOPT_URL,url.c_str());set(CURLOPT_PROXY,"");set(CURLOPT_NOPROXY,"*");
    set(CURLOPT_FOLLOWLOCATION,0L);set(CURLOPT_NOSIGNAL,1L);
    set(CURLOPT_HTTP_VERSION,static_cast<long>(CURL_HTTP_VERSION_1_1));
    set(CURLOPT_CONNECTTIMEOUT,post?4L:3L);set(CURLOPT_TIMEOUT,post?2400L:3L);
    set(CURLOPT_TCP_NODELAY,1L);set(CURLOPT_FAILONERROR,1L);
    set(CURLOPT_HEADERFUNCTION,Connection::callback<true>);set(CURLOPT_HEADERDATA,&c);
    set(CURLOPT_WRITEFUNCTION,Connection::callback<false>);set(CURLOPT_WRITEDATA,&c);
    h.add("Connection: close");
    if(post){
        h.add("Content-Type: application/json");h.add("Accept: text/event-stream");h.add("Expect:");
        set(CURLOPT_POSTFIELDSIZE,static_cast<long>(body.size()));set(CURLOPT_POSTFIELDS,body.c_str());
    }
    set(CURLOPT_HTTPHEADER,h.first);
    c.start=Clock::now();
    auto result=curl_easy_perform(client.get());auto seconds=elapsed(c.start);
    if(c.error)std::rethrow_exception(c.error);
    long status=0;
    require(curl_easy_getinfo(client.get(),CURLINFO_RESPONSE_CODE,&status)==CURLE_OK,"missing HTTP status");
    if(status&&status!=200)fail("local endpoint returned HTTP "+std::to_string(status));
    if(result!=CURLE_OK)fail(curl_easy_strerror(result));
    require(c.headers.success&&status==200,"invalid status");return seconds;
}
}
void HttpHeaders::line(View data){
    bytes=add(bytes,data.size());require(bytes<=(64u<<10),"HTTP headers too large");
    if(data.starts_with("HTTP/")){
        auto space=data.find(' ');
        require(space==8&&one_of(data.substr(0,space),{"HTTP/1.0","HTTP/1.1"}),"unsupported HTTP version");
        auto rest=trim(data.substr(space+1));auto code=integer(rest.substr(0,rest.find(' ')),999);
        require(!success&&(code==100||code==200),"unexpected HTTP status "+std::to_string(code));
        success=code==200;return;
    }
    if(trim(data).empty())return;
    auto colon=data.find(':');require(colon!=View::npos&&colon>0&&trim(data.substr(0,colon))==data.substr(0,colon),"malformed header");
    auto name=lower(Text(data.substr(0,colon)));auto value=trim(data.substr(colon+1));
    if(name=="content-length"){
        require(!chunked&&!has_size,"ambiguous response length");integer(value,response_limit);has_size=true;
    }else if(name=="transfer-encoding"){
        require(!has_size&&!chunked&&lower(Text(value))=="chunked","unsupported transfer encoding");chunked=true;
    }else if(name=="content-encoding")require(lower(Text(value))=="identity","compressed stream");
}
Port parse_port(View port){
    auto n=integer(port,65535);require(n>0,"invalid port");return static_cast<Port>(n);
}
void validate_model(View model){
    require(!model.empty()&&model.size()<=160&&std::none_of(model.begin(),model.end(),[](unsigned char c){return c<32||c==127;}),"invalid alias");
}
double transfer(const Json& spec,Port port,View model,std::function<void(View,double)> receive){
    validate_model(model);auto task=str(spec.at("task"));auto body=spec.at("body");
    require(task.size()<=80&&identifier(task),"short task ID required");
    require(body.is_object()&&body.at("messages").is_array(),"messages required");
    body["model"]=model;body["stream"]=true;body["stream_options"]={{"include_usage",true}};
    // Legacy fixtures omit the field and expect greedy sampling. Plans that
    // deliberately test a server default must also omit it on the wire.
    if(spec.value("server_temperature",false))
        require(!body.contains("temperature"),"ambiguous temperature");
    else if(!body.contains("temperature"))body["temperature"]=0;
    return exchange_local(port,body.dump(),std::move(receive));
}
Response request(const Json& spec,Port port,View model,const Observer& observe){
    Response r;
    r.seconds=transfer(spec,port,model,[&](View bytes,double at){
        if(observe)observe(bytes);
        r.stream.feed(bytes,at);
    });
    r.stream.complete(r.seconds);return r;
}
std::pair<Text,Json> idle_snapshot(Port port){
    Text data;exchange_local(port,{},[&](View chunk,double){
        require(data.size()+chunk.size()<(2u<<20),"status too large");data+=chunk;
    });
    auto v=parse_json(data);
    require(getstr(v,"phase")=="idle"&&v.at("running").is_null()&&v.at("queue").is_array()&&v.at("queue").empty(),"router busy");
    return {getstr(v,"active_model"),v.contains("last_request_finished_at")?v.at("last_request_finished_at"):Json(nullptr)};
}
}
