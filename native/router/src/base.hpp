#pragma once
#include "common.hpp"
#include "stream.hpp"
#include <atomic>
#include <condition_variable>
#include <deque>
#include <mutex>
#include <thread>
#include <csignal>
#include <poll.h>
#include <sys/file.h>
#include <sys/socket.h>
#include <netdb.h>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <arpa/inet.h>
#include <sys/un.h>
#include <spawn.h>
#include <sys/wait.h>

namespace station {
using namespace st;
using namespace std::chrono_literals;
using At=Clock::time_point;
using Delay=std::chrono::milliseconds;
inline At now(){return Clock::now();}
inline double stamp(){return std::chrono::duration<double>(std::chrono::system_clock::now().time_since_epoch()).count();}
inline Delay remaining(At until){return std::max(0ms,std::chrono::ceil<Delay>(until-now()));}
inline void pause_until(At until,Delay duration){std::this_thread::sleep_for(std::min(duration,remaining(until)));}
inline bool has(const Json& j,View key){return j.contains(key)&&!j.at(key).is_null();}
inline bool equals(const Json& j,View key,const Json& value){return j.contains(key)&&j.at(key)==value;}
inline const Json& field_or_null(const Json& obj,View key){
    static const Json empty=nullptr;return obj.contains(key)?obj.at(key):empty;
}
inline u64 opt_num(const Json& obj,View key,u64 fallback){
    return obj.contains(key)?count(obj.at(key)):fallback;
}
inline void log(View message){
    static std::mutex lock;
    std::lock_guard guard(lock);
    std::cerr<<message<<'\n';
}
inline Text safe_string(const Json& input){
    auto s=str(input);require(s.find('\0')==s.npos,"embedded NUL");return s;
}
inline fs::path path_of(const Json& input){
    auto s=safe_string(input);require(!s.empty()&&s[0]=='/',"absolute path required");return s;
}
inline bool model_id(View name){return name.size()<=90&&identifier(name);}
Delay deadline(const Json& cfg,View key,Delay fallback);
Words arguments(const Json& cfg);
Text ident();
Text owned(const fs::path& file,size_t limit=4u<<20,mode_t mask=0022);
Json config(const fs::path& file);
void private_dir(const fs::path& path);
void atomic_file(const fs::path& dest,View bytes);
Fd lock_file(const fs::path& file);
bool try_lock(int fd);
void nonblock(int fd);
bool readable(int fd);
struct Timeout:std::runtime_error{Timeout():std::runtime_error("timeout"){}};
void wait_fd(int fd,short events,At end,const std::function<void()>& check={});
void send_all(int fd,View data,At end);
ssize_t receive(int fd,void* dest,size_t bytes,At end,const std::function<void()>& check={});
Text read_exact(int fd,size_t bytes,At end);
struct Exec{
    int code;
    Text output;
};
Exec execute(Words args,Delay timeout,bool check=true,size_t limit=2u<<20,const Env& extra={});
Words lines(View raw);
template<class F>struct Final{
    F fn;
    bool enabled=true;
    explicit Final(F f):fn(std::move(f)){}
    Final(const Final&)=delete;
    ~Final(){if(enabled)try{fn();}catch(...){}}
};
}
