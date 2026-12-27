#pragma once
#include "backend.hpp"
#include "ask.hpp"
#include "events.hpp"
namespace station {
struct Job{
    Text name,id;
    At at;
    explicit Job(Text model,At start=now()):name(std::move(model)),id(ident()),at(start){}
    Json info()const;
    void note(View what,View suffix={})const;
};
class Delivery{
    int fd;
    const Job& job;
    Delay io,ping;
    std::mutex mutex;
    std::condition_variable cv;
    bool started=false,early=false,payload=false,safe=true,closed=false;
    std::atomic<bool> lost=false;
    At last=now();
    std::thread pulse;
    Text buffer;
    void write(View data);
    void start(const Reply& headers);
    void chunk(View data);
    void beat();
    void stop();
public:
    Delivery(int client,const Job& record,Delay gap,Delay interval);
    ~Delivery();
    void check()const;
    bool headers(const Reply& headers,bool events);
    void send(View data,bool boundary);
    void quiet();
    void finish(const Fault* fault=nullptr)noexcept;
};
std::optional<double> forward(const Backend& b,Ask ask,View model,View accept,const Job& job,Delivery& out);
}
