#include "stream.hpp"
namespace st {
namespace {
size_t characters(View s){
    // Parsed JSON strings are valid UTF-8. Count starting bytes, including ASCII.
    return std::count_if(s.begin(),s.end(),[](unsigned char c){return (c&0xc0)!=0x80;});
}
const Json& field(const Json& j,View key){
    static const Json missing=nullptr;
    auto it=j.find(key);return it==j.end()?missing:*it;
}
}
bool same_json(const Json& a,const Json& b){
    if(a.is_number_integer()&&b.is_number_integer())return a==b;
    if(a.type()!=b.type())return false;
    if(a.is_object()){
        if(a.size()!=b.size())return false;
        for(auto& [key,v]:a.items())if(!b.contains(key)||!same_json(v,b.at(key)))return false;
        return true;
    }
    if(a.is_array())return a.size()==b.size()&&std::equal(a.begin(),a.end(),b.begin(),same_json);
    return a==b;
}
bool strict_json(View text,const Json& truth){
    try{return same_json(parse_json(text),truth);}catch(const std::exception&){return false;}
}
Text lower(Text s){
    for(auto& c:s)if(c>='A'&&c<='Z')c+='a'-'A';
    return s;
}
void Stream::line(View data,double at){
    if(!data.starts_with("data:"))return;
    data=trim(data.substr(5));if(data.empty())return;
    require(!done,"data after terminal frame");
    if(data=="[DONE]"){done=true;return;}
    const auto v=parse_json(data);
    require(v.is_object()&&field(v,"error").is_null(),"inference error");
    if(field(v,"usage").is_object())usage=v.at("usage");
    if(field(v,"timings").is_object())timings=v.at("timings");
    auto& choices=field(v,"choices");
    if(choices.is_null())return;
    require(choices.is_array()&&choices.size()<=1,"expected one sequence");
    if(choices.empty())return;
    auto& c=choices.front();
    require(c.is_object()&&(!c.contains("index")||count(c.at("index"))==0),"nonzero choice index");
    auto& d=field(c,"delta");
    require(d.is_null()||d.is_object(),"invalid delta");
    auto text=getstr(d,"content"),reason=getstr(d,"reasoning_content");
    if(reason.empty())reason=getstr(d,"reasoning");
    auto& tools=field(d,"tool_calls");
    require(tools.is_null()||tools.is_array(),"invalid tool list");
    auto stop=getstr(c,"finish_reason");
    bool token=!text.empty()||!reason.empty()||!tools.empty();
    require(finish.empty()||(!token&&stop.empty()),"data after finish");
    if(!stop.empty()){
        require(one_of(stop,{"stop","length","tool_calls","function_call"}),"abnormally terminated stream");
        finish=stop;
    }
    if(!token)return;
    require(std::isfinite(at)&&at>=last,"nonmonotonic stream timings");
    ++events;if(!first)first=at;
    last=at;
    if(!visible&&(!text.empty()||!tools.empty()))visible=at;
    thought+=characters(reason);content+=text;
    for(auto& tool:tools){
        auto index=tool.contains("index")?count(tool.at("index")):0;
        require(index<4096&&tool.is_object(),"invalid tool index");
        auto& dst=calls[index];auto& fn=field(tool,"function");
        dst.first+=getstr(fn,"name");dst.second+=getstr(fn,"arguments");
    }
}
void Stream::feed(View chunk,double at){
    while(!chunk.empty()){
        auto n=chunk.find('\n');auto part=chunk.substr(0,n);
        require(carry.size()+part.size()<(2u<<20),"SSE line too long");
        if(n==View::npos){carry+=part;break;}
        if(carry.empty())line(part,at);
        else{carry+=part;line(carry,at);carry.clear();}
        chunk.remove_prefix(n+1);
    }
}
void Stream::complete(double at){
    if(!carry.empty()){line(carry,at);carry.clear();}
    require(done&&first&&!finish.empty(),"incomplete or empty response");
}
Json Stream::summarize(const Json& spec,double seconds)const{
    require(done&&first&&!finish.empty()&&carry.empty(),"incomplete or empty response");
    auto n=usage.contains("completion_tokens")?count(usage.at("completion_tokens")):count(field(timings,"predicted_n"));
    auto& limit=field(field(spec,"body"),"max_tokens");
    require(n>0&&(limit.is_null()||n<=count(limit)),"invalid completion size");
    require(*first>=0&&last>=*first&&seconds>=last&&std::isfinite(seconds),"invalid timings");
    Json rate=nullptr;
    if(n>1&&last>*first){double r=(n-1)/(last-*first);require(std::isfinite(r),"invalid rate");rate=r;}
    bool valid=(!spec.contains("expect")||trim(content)==str(spec.at("expect")))&&
        (!spec.contains("contains")||lower(content).find(lower(str(spec.at("contains"))))!=Text::npos);
    if(spec.contains("tool")){
        auto& tool=spec.at("tool");
        valid=valid&&finish=="tool_calls"&&calls.size()==1&&calls.contains(0)&&
            calls.at(0).first==str(tool.at("name"))&&strict_json(calls.at(0).second,tool.at("arguments"));
    }
    if(spec.contains("tokens"))valid=valid&&count(spec.at("tokens"))==n;
    Digest digest;digest.feed(content);
    if(!calls.empty()){
        Json data=Json::object();
        for(auto& [index,item]:calls)data[std::to_string(index)]=Json::array({item.first,item.second});
        digest.feed(View("\0",1));digest.feed(data.dump());
    }
    auto hash=digest.finish();if(spec.contains("sha256"))valid=valid&&str(spec.at("sha256"))==hash;
    return {{"task",field(spec,"task")},{"prompt",field(usage,"prompt_tokens")},{"first",*first},{"last",last},
        {"visible",visible?Json(*visible):Json(nullptr)},{"tokens",n},{"rate",rate},{"seconds",seconds},
        {"finish",finish},{"reason_chars",thought},{"chars",characters(content)},{"deltas",events},
        {"calls",calls.size()},{"valid",valid},{"sha256",hash}};
}
}
