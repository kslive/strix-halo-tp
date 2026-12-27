// Pass all bytes unchanged, including malformed records and large lines.
#include "events.hpp"
using namespace st;
int main(){return command([]{
    Fd out(::dup(STDOUT_FILENO));
    Events seen;char data[16384];
    for(;;){
        auto n=::read(STDIN_FILENO,data,sizeof data);
        if(n<0&&errno==EINTR)continue;
        syscheck(n>=0,"read SSE");if(!n)break;
        View bytes(data,n);seen.push(bytes);out.write(bytes);
    }
    std::cerr<<std::boolalpha<<"event="<<seen.event<<" output="<<seen.output<<" done="<<seen.done()<<" rate=";
    if(seen.rate)std::cerr<<*seen.rate;
    else std::cerr<<"unknown";
    std::cerr<<'\n';
});}
