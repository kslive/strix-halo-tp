// Compare the standalone C++ marker scanner to an independent byte-at-a-time reader.
#include "replay.hpp"
#include <bit>
#include <csignal>
#include <sys/socket.h>
#include <sys/wait.h>
namespace st::scan {
namespace {
static_assert(std::endian::native==std::endian::little&&sizeof(u32)==4);
void send32(const Fd& fd,u32 word){fd.write(View(reinterpret_cast<const char*>(&word),sizeof word));}
u64 random_word(u64& state){state^=state<<13;state^=state>>7;state^=state<<17;return state;}
int wait_for(pid_t pid)noexcept{
    int status;
    for(;;){
        if(::waitpid(pid,&status,0)==pid)return status;
        if(errno!=EINTR)return -1;
    }
}
}
Worker::Worker(const fs::path& path,u32 repetitions):iterations(repetitions){
    require(iterations<=10000,"too many replays");
    int pair[2];syscheck(!::socketpair(AF_UNIX,SOCK_STREAM,0,pair),"scanner socket");
    fd=Fd(pair[0]);Fd child(pair[1]);
    require(fd.get()>2&&child.get()>2,"reserve standard descriptors");
    timeval timeout{10,0};
    for(int option:{SO_RCVTIMEO,SO_SNDTIMEO})
        syscheck(!::setsockopt(fd.get(),SOL_SOCKET,option,&timeout,sizeof timeout),"scanner timeout");
    syscheck(!::fcntl(fd.get(),F_SETFD,FD_CLOEXEC),"scanner descriptor");
    auto exe=path.c_str();
    pid=::fork();
    if(pid==0){
        if(::dup2(pair[1],STDIN_FILENO)<0||::dup2(pair[1],STDOUT_FILENO)<0)_exit(126);
        ::close(pair[0]);::close(pair[1]);::execl(exe,exe,static_cast<char*>(nullptr));_exit(127);
    }
    syscheck(pid>0,"fork scanner");
    try{send32(fd,iterations);}catch(...){::kill(pid,SIGKILL);wait_for(pid);throw;}
}
Worker::~Worker(){
    if(pid>0){::kill(pid,SIGKILL);wait_for(pid);}
}
void Worker::close(){
    require(pid>0,"scanner already closed");::shutdown(fd.get(),SHUT_WR);
    int status=wait_for(std::exchange(pid,-1));
    require(status>=0&&WIFEXITED(status)&&WEXITSTATUS(status)==0,"scanner process failed");
}
unsigned char Worker::send(View bytes){
    require(bytes.size()<=65536,"packet too large");
    send32(fd,bytes.size());fd.write(bytes);
    if(iterations&&!bytes.empty())return 0;
    unsigned char result=0;fd.read(&result,1);return result;
}
double Worker::time(u32 signature){
    u32 result=0;
    auto start=Clock::now();fd.write("G");fd.read(&result,sizeof result);
    auto dt=std::chrono::duration_cast<std::chrono::nanoseconds>(Clock::now()-start).count();
    require(result==signature&&dt>0,"incorrect replay result");return dt;
}
unsigned char Reference::feed(View packet){
    bool safe=false;
    for(char c:packet){
        safe=false;
        if(c!='\n'){
            if(line.size()<=65536)line+=c;
            continue;
        }
        View current=line;
        if(current.ends_with('\r'))current.remove_suffix(1);
        safe=previous&&current.empty();events+=safe;
        if(line.size()<=65536&&current.starts_with("data:")&&trim(current.substr(5)," \t")=="[DONE]")done=true;
        line.clear();previous=true;
    }
    return ((events&63)<<2)|(done?2:0)|static_cast<unsigned>(safe);
}
Packets fixture(unsigned n){
    Packets packets;
    for(unsigned i=0;i<n;++i)packets.push_back(
        "data: {\"id\": \"bench\", \"object\": \"chat.completion.chunk\", \"created\": 1, \"model\": \"offline\", "
        "\"choices\": [{\"index\": 0, \"delta\": {\"content\": \""+std::to_string(i)+" こんにちは\"}, \"finish_reason\": null}]}\n\n");
    packets.emplace_back("data: [DONE]\n\n");return packets;
}
Json verify(const fs::path& path){
    Worker worker(path);u64 frames=0,streams=0;
    auto run=[&](const Packets& data){
        ++streams;Reference reference;require(!worker.send({}),"reset mismatch");
        for(auto& packet:data){
            ++frames;require(!packet.empty()&&worker.send(packet)==reference.feed(packet),"marker mismatch at fragment "+std::to_string(frames));
        }
    };
    Text marker=": ping\n\ndata: {\"text\":\"[DONE]\"}\n\nxdata: [DONE]\r\n\r\ndata:\t [DONE] \t\r\n\r\n";
    for(size_t i=1;i<marker.size();++i)run({marker.substr(0,i),marker.substr(i)});
    Packets bytes;for(char c:marker)bytes.emplace_back(1,c);run(bytes);
    run({Text(65536,'!'),"\n","data: [DONE]\n","\n"});run({"data: [DONE]x\n\ndata: [DONE]"});
    run({Text(32767,'\n'),"\r","\n","\n\n\n"});
    run({Text(41,'x')+"data:"+Text(59,' '),"[DONE]\n\n"});
    run({"data:"+Text(200,' '),"[DONE]\r","\n\r\n"});
    run({"data:"+Text(65531,' '),"[DONE]\n\n","data: [DONE]\n\n"});
    run({"data:"+Text(65525,' '),"[DONE]\n\n"});
    auto blob=join(fixture(4),"");
    for(unsigned i=0;i<20;++i){
        u64 seed=17+i;View rest=blob;Packets pieces;
        while(!rest.empty()){
            auto n=std::min<size_t>(rest.size(),1+random_word(seed)%(9+7*i));
            pieces.emplace_back(rest.substr(0,n));rest.remove_prefix(n);
        }
        run(pieces);
    }
    worker.close();require(streams==96,"unexpected fixture count");return {{"streams",streams},{"frames",frames}};
}
Json replay(const fs::path& path,const Packets& packets,unsigned rounds,unsigned repeats){
    require(rounds>0&&repeats>0&&!packets.empty()&&packets.size()<=65536,"invalid replay");
    u64 size=0;u32 signature=0;
    Reference ref;Worker worker(path,repeats);
    for(auto& p:packets){
        size=add(size,p.size());require(size<=16777216&&!p.empty(),"packet bound");
        signature+=ref.feed(p);worker.send(p);
    }
    require(ref.done&&worker.send({})=='R',"replay setup failed");
    signature*=repeats;worker.time(signature);
    std::vector<double> elapsed_ns;
    for(unsigned i=0;i<rounds;++i)elapsed_ns.push_back(worker.time(signature));
    worker.close();
    return {{"bytes",size},{"packets",packets.size()},{"rounds",rounds},{"repeats",repeats},
            {"elapsed_ns",{{"cpp",elapsed_ns}}},{"us_per_stream",{{"cpp",std::round(median(elapsed_ns)/repeats)/1000.}}}};
}
}
