#pragma once
#include "base.hpp"
namespace station {
struct Address{
    sockaddr_storage storage{};
    socklen_t len=0;
    sockaddr* pointer(){return reinterpret_cast<sockaddr*>(&storage);}
    const sockaddr* pointer()const{return reinterpret_cast<const sockaddr*>(&storage);}
    int family()const{return storage.ss_family;}
    Port port()const;
    Text host()const;
    bool internal()const;
};
Address address(View host,Port port);
Address endpoint(View url);
Address local_address(int fd);
Fd tcp(int family);
Fd listen_tcp(const Address& addr);
Fd connect_tcp(const Address& addr,At end,const std::function<void()>& check={});
Fd accept_fd(int fd,At until);
class Listener{
    using Handle=std::function<void(int)>;
    Fd listener;
    std::mutex mutex;
    std::condition_variable cv;
    size_t active=0,limit;
    Handle handle;
    std::atomic<bool> closing=false;
    void loop();
    std::thread thread;
public:
    Listener(Fd bound,size_t capacity,Handle handler);
    ~Listener();
    Address bound()const{return local_address(listener.get());}
};
struct Fault:std::exception{
    unsigned status;
    Text code,message;
    Json remote=nullptr;
    Fault(unsigned s,View c,View m):status(s),code(c),message(m){}
    const char* what()const noexcept override{return code.c_str();}
    Json error()const{
        if(remote.is_object())return remote;
        return {{"type","local_router_error"},{"code",code},{"message",message}};
    }
    static Fault bad(){return {502,"backend_error","Local backend connection failed"};}
    static Fault slow(){return {504,"backend_error","Local backend timed out"};}
    static Fault gone(){return {499,"disconnected","Client disconnected"};}
    static Fault unavailable(){return {503,"model_unavailable","Model files are incomplete or unavailable"};}
};
struct Request{Text method,target,accept,body;};
struct Reply{
    unsigned status=0;
    Text mime,encoding,retry;
};
struct ResponseHooks{
    std::function<void(const Reply&)> headers;
    std::function<void(View)> body;
    std::function<void()> check;
};
Request receive_request(int fd,size_t max,Delay io);
void fetch(const Address& addr,View target,std::optional<View> body,View accept,At end,Delay io,const ResponseHooks& hooks,
           size_t limit=1024u<<20);
std::optional<Json> probe(const Address& addr,View target,At end);
void reply(int fd,unsigned status,View mime,View raw,Delay io=15s,View id={});
void reply(int fd,unsigned status,const Json& value,Delay io=15s,View id={});
Text response_head(const Reply& info,View id,std::optional<size_t> size);
}
