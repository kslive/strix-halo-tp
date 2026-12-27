#pragma once
#include "forward.hpp"
namespace station {
class Router:public std::enable_shared_from_this<Router>{
    fs::path path,marker;
    size_t pending,max;
    Words halt;
    Delay queue,command_timeout,settle_timeout,delay,poll,write,ping;
    std::mutex mutex;
    std::condition_variable cv;
    std::deque<Job> waiting;
    std::optional<Job> running;
    Text active,prior,phase="idle",observation="unknown",uncertain;
    double at=0,finished=0;
    std::map<Text,Json> speeds;
    u64 revision=0;
    bool probing=false;
    At after{};
    void refresh();
    void probe_all(u64 rev);
    void command(const Words& args,Delay limit);
    void settle(const Backend& b,bool complete);
    void begin(const Job& job);
    void end();
    void transaction(const Backend& b,const Job& job,Delivery& out,Ask ask,View accept);
    void release(const Job& job);
public:
    std::vector<Backend> models;
    explicit Router(const Json& cfg);
    size_t capacity()const{return pending+24;}
    const Backend* profile(View name)const;
    void mark(View next);
    bool has_waiters();
    Json catalog()const;
    Json status();
    void reserve(const Job& job,const std::function<void()>& check,const std::function<void()>& task);
    void stop();
    Text activate(const Backend& b,const std::function<void()>& check={});
    void route(int fd);
};
}
