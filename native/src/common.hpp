// Shared by the command-line tools. No interpreter or implicit downloads.
#pragma once
#include <nlohmann/json.hpp>
#include <algorithm>
#include <array>
#include <cerrno>
#include <charconv>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <functional>
#include <iomanip>
#include <iostream>
#include <map>
#include <memory>
#include <numeric>
#include <optional>
#include <set>
#include <span>
#include <sstream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <system_error>
#include <utility>
#include <vector>
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>

namespace st {
namespace fs = std::filesystem;
using Json = nlohmann::ordered_json;
using Text = std::string;
using View = std::string_view;
using Words = std::vector<Text>;
using Env = std::map<Text,Text>;
using Clock = std::chrono::steady_clock;
using u64 = std::uint64_t;
using u32 = std::uint32_t;
using Bytes = std::vector<std::uint8_t>;

[[noreturn]] inline void fail(View reason){throw std::runtime_error(Text(reason));}
inline void require(bool test,View reason){if(!test) fail(reason);}
inline void syscheck(bool ok,const char* operation){
    if(!ok) throw std::system_error(errno,std::generic_category(),operation);
}
template<class F> int command(F&& f){
    ::umask(0077);
    try{f();return 0;}catch(const std::exception& e){std::cerr<<"Error: "<<e.what()<<'\n';return 1;}
}
template<class F> void rejects(F&& f){
    try{f();}catch(const std::exception&){return;}fail("invalid input accepted");
}
inline Text str(const Json& value){return value.get<Text>();}
inline Text getstr(const Json& j,View k,Text fallback={}){
    auto i=j.find(k); return i==j.end()||i->is_null()?fallback:str(*i);
}
inline u64 count(const Json& value){
    require(value.is_number_unsigned()||(value.is_number_integer()&&value.get<std::int64_t>()>=0),"expected a nonnegative integer");
    return value.get<u64>();
}
inline u64 integer(View s,u64 max=UINT64_MAX){
    u64 v=0; auto [end,ec]=std::from_chars(s.data(),s.data()+s.size(),v);
    require(ec==std::errc{}&&end==s.data()+s.size()&&v<=max,"expected unsigned integer within range");return v;
}
inline double real(const Json& v){double x=v.get<double>();require(std::isfinite(x),"non-finite sample");return x;}
inline u64 add(u64 a,u64 b){require(a<=UINT64_MAX-b,"size overflow");return a+b;}
inline u64 mul(u64 a,u64 b){require(!b||a<=UINT64_MAX/b,"size overflow");return a*b;}
inline double elapsed(Clock::time_point start){return std::chrono::duration<double>(Clock::now()-start).count();}
inline View trim(View v,View chars=" \t\n\r\f\v"){
    auto b=v.find_first_not_of(chars);return b==v.npos?View{}:v.substr(b,v.find_last_not_of(chars)-b+1);
}
inline Text fixed(double x,int precision){
    std::ostringstream s;s<<std::fixed<<std::setprecision(precision)<<x;return s.str();
}
inline Words keys(const Json& obj){
    require(obj.is_object(),"expected object");Words v;
    for(const auto& item:obj.items())v.push_back(item.key());
    return v;
}
inline bool one_of(View v,std::initializer_list<View> choices){
    return std::find(choices.begin(),choices.end(),v)!=choices.end();
}
inline Text env(const char* key,Text fallback={}){
    const char* p=std::getenv(key);return p?p:fallback;
}
struct Args{
    Words positional;
    Env flags;
    Args(Words words,std::initializer_list<View> named,std::initializer_list<View> switches={});
    bool has(View key)const{return flags.contains(Text(key));}
    Text get(View key,Text fallback={})const{
        auto i=flags.find(Text(key));return i==flags.end()?fallback:i->second;
    }
    const Text& need(View key)const{
        auto it=flags.find(Text(key));if(it==flags.end())fail("missing "+Text(key));return it->second;
    }
};
class Fd{
    int fd=-1;
public:
    Fd()=default;
    explicit Fd(int n):fd(n){syscheck(fd>=0,"open");}
    Fd(const Fd&)=delete;
    Fd& operator=(const Fd&)=delete;
    Fd(Fd&& o)noexcept:fd(std::exchange(o.fd,-1)){}
    Fd& operator=(Fd&& o)noexcept{std::swap(fd,o.fd);return *this;}
    ~Fd(){if(fd>=0)::close(fd);}
    int get()const{return fd;}
    void write(View bytes)const;
    void read(void* buf,size_t len)const;
    u64 size()const;
    u64 seek(u64 offset)const;
    void sync()const{syscheck(!::fsync(fd),"flush file");}
};
struct TempDir{
    fs::path path;
    explicit TempDir(const fs::path& parent,View prefix=".tmp-");
    TempDir(const TempDir&)=delete;
    TempDir& operator=(const TempDir&)=delete;
    ~TempDir(){if(!path.empty()){std::error_code ec;fs::remove_all(path,ec);}}
};
class Digest{
    struct State;
    std::unique_ptr<State> state;
public:
    explicit Digest(bool blob=false);
    ~Digest();
    void feed(View s);
    Text finish();
};
fs::path root();
fs::path absolute_path(const fs::path& raw);
bool identifier(View name);
Text quote(View s);
Text join(const Words& parts,View sep);
Text read_file(const fs::path& file,size_t max=128u<<20);
Json json(const fs::path& file);
Json parse_json(View text);
Text sha256(View s);
Text file_hash(int fd,u64 offset=0,std::optional<u64> git_size={});
Text file_hash(const fs::path& file);
Text escape_xml(View s);
double median(std::vector<double> data);
double harmonic(const std::vector<double>& data);
void copy_exact(const Fd& src,u64 start,u64 length,const Fd& out);
void write_new(const fs::path& file,View data);
void move_new(const fs::path& src,const fs::path& dest);
}
