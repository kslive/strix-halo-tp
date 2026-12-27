#include "bench.hpp"
using namespace st;
namespace {
Text frame(const Json& delta){
    return "data: "+Json({{"choices",Json::array({{{"delta",delta}}})}}).dump()+"\r\n\r\n";
}
Text terminal(Text finish,u64 tokens){
    return "data: "+Json({{"choices",Json::array({{{"finish_reason",finish}}})},
            {"usage",{{"completion_tokens",tokens},{"prompt_tokens",22},{"prompt_tokens_details",{{"cached_tokens",10}}}}}}).dump()+"\n\ndata: [DONE]\n\n";
}
void splits(){
    auto s=frame({{"role","assistant"}})+frame({{"reasoning_content","ёπ三"}})+frame({{"content","✓"}})+
           frame({{"content"," 🐟"}})+terminal("stop",9);
    Json spec={{"task","fixture"},{"expect","✓ 🐟"},{"tokens",9}};
    for(size_t width=1;width<=s.size();++width){
        Stream a;double t=0;
        for(size_t i=0;i<s.size();i+=width)a.feed(View(s).substr(i,width),++t);
        a.complete(t);
        auto log=a.summarize(spec,t);
        require(log.at("valid").get<bool>()&&count(log.at("chars"))==3&&count(log.at("reason_chars"))==3&&
            count(log.at("deltas"))==3&&str(log.at("sha256"))==sha256("✓ 🐟"),"UTF-8 stream split");
        require(log.dump().find("🐟")==Text::npos,"printed raw answer");
    }
}
void bad(){
    for(Text x:{"[]","{","{\"error\":{}}","{\"choices\":[{},{}]}","{\"choices\":[{\"index\":1}]}",
        "{\"choices\":[{\"finish_reason\":\"content_filter\"}]}","{\"choices\":[],\"choices\":[]}"}){
        rejects([&]{Stream s;s.line("data: "+x,1);});
    }
    rejects([]{Stream s;s.line("data: [DONE]",1);s.complete(2);});
    rejects([]{Stream s;s.feed(frame({{"content","test"}}),1);s.complete(2);});
    rejects([]{Stream s;s.feed(Text(2u<<20,'x'),1);});
    rejects([]{Stream s;s.feed(frame({{"content","a"}}),2);s.feed(frame({{"content","b"}}),1);});
    Stream s;s.feed(frame({{"content","a"}})+terminal("stop",3),2);s.complete(3);
    rejects([&]{s.summarize({{"body",{{"max_tokens",2}}}},3);});
    rejects([&]{s.summarize(Json::object(),1);});rejects([&]{s.line("data: [DONE]",4);});
    rejects([]{parse_port("0");});rejects([]{parse_port("65536");});rejects([]{validate_model("bad\nalias");});
    rejects([]{parse_json(Text(160,'[')+Text(160,']'));});
}
void headers(){
    for(auto line:{"HTTP/1.1 302 Moved","HTTP/1.0 500 Error","Content-Encoding: gzip","content-length: 134217729",
                   "Transfer-Encoding: gzip","Content-Length: 1, 1","Bad Header"}){
        rejects([&]{HttpHeaders h;h.line(line);});
    }
    for(auto line:{"Content-Length: 1","Transfer-Encoding: Chunked"}){
        rejects([&]{HttpHeaders h;h.line("content-length: 1");h.line(line);});
        rejects([&]{HttpHeaders h;h.line("transfer-encoding: chunked");h.line(line);});
    }
    HttpHeaders h;h.line("HTTP/1.1 100 Continue");h.line("HTTP/1.1 200 OK");h.line("Transfer-Encoding: CHUNKED");
    require(h.chunked&&h.success,"HTTP status");rejects([&]{h.line(Text(65536,'a'));});
}
void tool(){
    Stream s;
    auto part=[&](Text name,Text args,double t){
        Json tool={{"index",0},{"function",{{"name",name},{"arguments",args}}}};
        s.feed(frame({{"tool_calls",Json::array({tool})}}),t);
    };
    part("check_","{\"sku\":\"AX-381\",",1);
    part("stock","\"warehouse\":7}",2);
    s.feed(terminal("tool_calls",15),3);
    s.complete(4);
    auto want=parse_json(R"({"tool":{"name":"check_stock","arguments":{"warehouse":7,"sku":"AX-381"}}})");
    auto row=s.summarize(want,4);
    require(row.at("valid").get<bool>()&&row.dump().find("AX-381")==Text::npos,"split tool");
    Suite config;require(config.grade("tool",s).value(),"tool grade");
    s.calls[0].second=R"({"sku":"AX-381","warehouse":1,"warehouse":7})";
    require(!config.grade("tool",s).value(),"duplicate field");
}
void timings(){
    Suite config;auto spec=config.spec("test","qwen","py_cache",0);
    auto make=[&](const std::vector<Json>& parts){
        double t=0;Stream s;
        for(auto& d:parts)s.feed(frame(d),++t);
        s.feed(terminal("length",320),++t);s.complete(t);
        return config.row(s,spec,t);
    };
    auto r=make({{{"content","first"}},{{"content","middle"}},{{"content","last"}}});
    require(real(r.at("first"))==1&&real(r.at("last"))==3&&real(r.at("seconds"))==4&&real(r.at("rate"))==159.5&&
            count(r.at("cache"))==10&&r.dump().find("middle")==Text::npos,"interval or privacy");
    require(real(summary(std::array{r}).at("median"))==159.5,"false summary");
    auto mixed=make({{{"reasoning_content","abc"}},{{"content","def"}}});
    require(real(mixed.at("visible"))==2&&count(mixed.at("chars"))==3&&count(mixed.at("reason_chars"))==3,"hidden reasoning");
    for(auto& invalid:{mixed,make({{{"content","x"}}}),make({{{"reasoning","x"}},{{"reasoning","y"}}})})
        rejects([&]{summary(std::array{invalid});});
}
}
int main(){return command([]{splits();bad();headers();tool();timings();});}
