#include "events.hpp"
using namespace st;
int main(){return command([]{
    require(station_scan_size()==sizeof(Scan),"scanner ABI");
    View data=": hello\r\n\r\ndata:{\"choices\":[{\"delta\":{\"reasoning_content\":\"yes\"}}]}\n\ndata: {\"timings\":{\"predicted_per_second\":12.5}}\n\ndata:\t[DONE] \r\n\r\n";
    for(size_t i=0;i<=data.size();++i){
        Events s;require(s.safe(),"starting boundary");
        s.push(data.substr(0,i));s.push(data.substr(i));
        require(s.done()&&s.output&&s.event&&!s.safe()&&s.rate==12.5,"fragment boundary");
    }
    Events s;s.push(Text(65538,'x'));
    s.push("data: [DONE]\n\ndata: {\"choices\":[{\"delta\":{\"tool_calls\":[{}]}}],\"text\":\"[DONE]\",\"v\":{\"timings\":{\"predicted_per_second\":10}}}\n");
    require(!s.done()&&!s.safe()&&s.output&&!s.rate,"oversize or false terminal event");
    s.push("\r\n");require(s.safe(),"empty line");
    s.push("data: [DONE]\n");require(s.done(),"missing terminal event");
    Events e;e.push("data: {bad\n\ndata: {\"choices\":[{\"delta\":{\"content\":\"\"}}]}\n\n");
    require(!e.output&&e.safe()&&!e.done()&&e.event,"invalid or empty event");
});}
