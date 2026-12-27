// Loopback-only benchmark client. Never record prompts, text or tool arguments in reports.
#pragma once
#include "common.hpp"
namespace st {
using Port=std::uint16_t;
using Observer=std::function<void(View)>;
struct Stream{
    std::optional<double> first,visible;
    double last=0;
    bool done=false;
    u64 events=0,thought=0;
    Text content,finish;
    std::map<u64,std::pair<Text,Text>> calls;
    Json usage,timings;
    void line(View data,double at);
    void feed(View chunk,double at);
    void complete(double at);
    Json summarize(const Json& spec,double seconds)const;
private:
    Text carry;
};
struct Response{Stream stream;double seconds=0;};
struct HttpHeaders{
    size_t bytes=0;
    bool chunked=false,has_size=false,success=false;
    void line(View data);
};
bool same_json(const Json& value,const Json& truth);
bool strict_json(View bytes,const Json& truth);
Text lower(Text s);
Port parse_port(View port);
void validate_model(View model);
double transfer(const Json& spec,Port port,View model,std::function<void(View,double)> receive);
Response request(const Json& spec,Port port,View model,const Observer& observe={});
std::pair<Text,Json> idle_snapshot(Port port);
}
