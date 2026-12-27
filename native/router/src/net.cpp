#include "net.hpp"
namespace station {
using V4=sockaddr_in;
using V6=sockaddr_in6;
Port Address::port()const{
    if(family()==AF_INET)return ntohs(reinterpret_cast<const V4*>(pointer())->sin_port);
    require(family()==AF_INET6,"invalid address type");
    return ntohs(reinterpret_cast<const V6*>(pointer())->sin6_port);
}
Text Address::host()const{
    char ip[INET6_ADDRSTRLEN]{};
    auto p=family()==AF_INET?static_cast<const void*>(&reinterpret_cast<const V4*>(pointer())->sin_addr):
                             static_cast<const void*>(&reinterpret_cast<const V6*>(pointer())->sin6_addr);
    require(::inet_ntop(family(),p,ip,sizeof ip),"address formatting");
    return (family()==AF_INET?Text(ip):"["+Text(ip)+"]")+":"+std::to_string(port());
}
bool Address::internal()const{
    if(family()==AF_INET){
        auto v=ntohl(reinterpret_cast<const V4*>(pointer())->sin_addr.s_addr);
        return (v>>24)==127;
    }
    auto& a=reinterpret_cast<const V6*>(pointer())->sin6_addr;
    return IN6_IS_ADDR_LOOPBACK(&a);
}
Address address(View host,Port port){
    require(!host.empty()&&host.find('\0')==host.npos,"invalid host");
    if(host=="localhost")host="127.0.0.1";
    Address a;
    if(host.find(':')==host.npos){
        V4 v{};v.sin_family=AF_INET;v.sin_port=htons(port);
        require(::inet_pton(AF_INET,Text(host).c_str(),&v.sin_addr)==1,"invalid IPv4");
        std::memcpy(&a.storage,&v,sizeof v);a.len=sizeof v;
    }else{
        V6 v{};v.sin6_family=AF_INET6;v.sin6_port=htons(port);
        require(::inet_pton(AF_INET6,Text(host).c_str(),&v.sin6_addr)==1,"invalid IPv6");
        std::memcpy(&a.storage,&v,sizeof v);a.len=sizeof v;
    }
    return a;
}
Address endpoint(View url){
    require(url.starts_with("http://"),"expected HTTP endpoint");
    url.remove_prefix(7);
    while(url.ends_with("/"))url.remove_suffix(1);
    require(!url.empty()&&url.find_first_of("/@#?%")==url.npos,"invalid backend address");
    View host,rest;
    if(url.starts_with("[")){
        auto end=url.find(']');
        require(end!=url.npos,"invalid IPv6 address");
        host=url.substr(1,end-1);rest=url.substr(end+1);
        require(host.find(':')!=host.npos,"invalid IPv6 address");
    }else{
        auto i=url.find(':');host=url.substr(0,i);rest=url.substr(host.size());
    }
    require(rest.empty()||rest.starts_with(':'),"invalid port");
    auto addr=address(host,rest.empty()?80:parse_port(rest.substr(1)));
    require(addr.internal(),"expected private endpoint");return addr;
}
Address local_address(int fd){
    Address a;a.len=sizeof a.storage;
    syscheck(!::getsockname(fd,a.pointer(),&a.len),"getsockname");return a;
}
Fd tcp(int family){
#ifdef __linux__
    Fd fd(::socket(family,SOCK_STREAM|SOCK_CLOEXEC|SOCK_NONBLOCK,0));
#else
    Fd fd(::socket(family,SOCK_STREAM,0));nonblock(fd.get());
#endif
    int yes=1;
    syscheck(!::setsockopt(fd.get(),IPPROTO_TCP,TCP_NODELAY,&yes,sizeof yes),"tcp_nodelay");
    return fd;
}
Fd listen_tcp(const Address& addr){
    auto fd=tcp(addr.family());int yes=1;
    syscheck(!::setsockopt(fd.get(),SOL_SOCKET,SO_REUSEADDR,&yes,sizeof yes),"reuse address");
    if(addr.family()==AF_INET6)syscheck(!::setsockopt(fd.get(),IPPROTO_IPV6,IPV6_V6ONLY,&yes,sizeof yes),"IPv6 only");
    syscheck(!::bind(fd.get(),addr.pointer(),addr.len),"bind");
    syscheck(!::listen(fd.get(),512),"listen");return fd;
}
Fd connect_tcp(const Address& addr,At end,const std::function<void()>& check){
    auto fd=tcp(addr.family());
    if(::connect(fd.get(),addr.pointer(),addr.len)){
        syscheck(errno==EINPROGRESS,"connect");
        wait_fd(fd.get(),POLLOUT,end,check);
        int e=0;socklen_t n=sizeof e;
        syscheck(!::getsockopt(fd.get(),SOL_SOCKET,SO_ERROR,&e,&n),"connect status");
        if(e)throw std::system_error(e,std::generic_category(),"connect");
    }
    return fd;
}
Fd accept_fd(int fd,At until){
    for(;;){
        wait_fd(fd,POLLIN,until);
        sockaddr_storage a{};socklen_t n=sizeof a;
#ifdef __linux__
        int c=::accept4(fd,reinterpret_cast<sockaddr*>(&a),&n,SOCK_NONBLOCK|SOCK_CLOEXEC);
#else
        int c=::accept(fd,reinterpret_cast<sockaddr*>(&a),&n);
#endif
        if(c<0&&(errno==EAGAIN||errno==EINTR||errno==ECONNABORTED||errno==EWOULDBLOCK))continue;
        Fd client(c);
#ifndef __linux__
        nonblock(c);
#endif
        if(a.ss_family==AF_INET||a.ss_family==AF_INET6){
            int yes=1;syscheck(!::setsockopt(c,IPPROTO_TCP,TCP_NODELAY,&yes,sizeof yes),"tcp_nodelay");
        }
        return client;
    }
}
Listener::Listener(Fd bound,size_t capacity,Handle handler):
    listener(std::move(bound)),limit(capacity),handle(std::move(handler)),thread([this]{loop();}){}
Listener::~Listener(){
    closing=true;cv.notify_all();thread.join();
    std::unique_lock lock(mutex);cv.wait(lock,[&]{return active==0;});
}
void Listener::loop(){
    while(!closing){
        try{
            std::unique_lock lock(mutex);cv.wait(lock,[&]{return active<limit||closing;});
            if(closing)return;
            lock.unlock();
            auto client=accept_fd(listener.get(),now()+250ms);
            lock.lock();++active;lock.unlock();
            try{
                std::thread([this,c=std::move(client)]()mutable{
                    try{handle(c.get());}catch(...){}
                    c=Fd();
                    std::lock_guard lock(mutex);--active;cv.notify_all();
                }).detach();
            }catch(...){
                lock.lock();--active;throw;
            }
        }catch(const Timeout&){}catch(...){std::this_thread::sleep_for(50ms);}
    }
}
}
