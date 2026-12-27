// Pass two owner-only local Unix sockets to the GLM ranks. The operator sets up SSH.
#include "launch.hpp"
#include <poll.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <thread>
namespace st {
void private_file(const fs::path& path,bool dir){
    struct stat s{};syscheck(!::lstat(path.c_str(),&s),"private input");
    require(s.st_uid==getuid()&&!(s.st_mode&0077)&&(dir?S_ISDIR(s.st_mode):(S_ISREG(s.st_mode)&&s.st_nlink==1)),"expected private owner-only input");
}
namespace {
void wait_io(int fd,short events,Clock::time_point deadline){
    pollfd p{fd,events,0};
    for(;;){
        auto left=std::chrono::duration_cast<std::chrono::milliseconds>(deadline-Clock::now()).count();
        require(left>0,"timed out waiting for GLM peer");
        int n=::poll(&p,1,static_cast<int>(std::min<long long>(left,180000)));
        if(n<0&&errno==EINTR)continue;
        syscheck(n>=0,"poll");
        require(n&&((p.revents&events)!=0),"missing or closed GLM peer");
        return;
    }
}
sockaddr_un address(const fs::path& p){
    sockaddr_un a{};a.sun_family=AF_UNIX;
#ifdef __APPLE__
    a.sun_len=sizeof a;
#endif
    require(p.string().size()<sizeof a.sun_path,"use a shorter socket path");
    std::memcpy(a.sun_path,p.c_str(),p.string().size()+1);return a;
}
struct Listener{
    fs::path path;
    struct stat identity{};
    Fd fd;
    explicit Listener(const fs::path& p):path(p),fd(::socket(AF_UNIX,SOCK_STREAM,0)){
        auto a=address(p);
        syscheck(!::bind(fd.get(),reinterpret_cast<sockaddr*>(&a),sizeof a),"bind GLM socket");
        syscheck(!::lstat(path.c_str(),&identity),"inspect GLM socket");
    }
    ~Listener(){
        struct stat st{};
        if(!::lstat(path.c_str(),&st)&&S_ISSOCK(st.st_mode)&&identity.st_dev==st.st_dev&&identity.st_ino==st.st_ino)
            ::unlink(path.c_str());
    }
};
Fd dial(const fs::path& path,Clock::time_point deadline){
    struct stat s{};syscheck(!::lstat(path.c_str(),&s),"create both SSH socket forwards first");
    require(S_ISSOCK(s.st_mode)&&s.st_uid==getuid(),"unexpected Unix forward");
    auto a=address(path);
    Fd fd(::socket(AF_UNIX,SOCK_STREAM,0));
    syscheck(::fcntl(fd.get(),F_SETFL,O_NONBLOCK)==0,"nonblocking connect");
    while(::connect(fd.get(),reinterpret_cast<sockaddr*>(&a),sizeof a)<0){
        if(errno==EAGAIN&&Clock::now()<deadline){std::this_thread::sleep_for(std::chrono::milliseconds(10));continue;}
        syscheck(errno==EINPROGRESS,"connect Unix forward");wait_io(fd.get(),POLLOUT,deadline);
        int e=0;socklen_t n=sizeof e;
        syscheck(!::getsockopt(fd.get(),SOL_SOCKET,SO_ERROR,&e,&n),"Unix forward status");
        require(!e,"forward connection failed");break;
    }
    return fd;
}
}
std::vector<Fd> channels(const fs::path& dir,View role,Env& vars,int seconds){
    require(one_of(role,{"rank0","rank1"}),"unknown GLM role");
    if(::mkdir(dir.c_str(),0700))syscheck(errno==EEXIST,"create socket folder");
    private_file(dir,true);
    auto deadline=Clock::now()+std::chrono::seconds(role=="rank0"?seconds:std::min(seconds,30));
    std::array<fs::path,2> names={dir/"link.sock",dir/"control.sock"};
    std::vector<Fd> clients;
    if(role=="rank0"){
        std::vector<std::unique_ptr<Listener>> sockets;
        for(auto& path:names){
            auto& host=sockets.emplace_back(std::make_unique<Listener>(path));
            syscheck(::listen(host->fd.get(),1)==0,"listen GLM");
            syscheck(::fcntl(host->fd.get(),F_SETFL,O_NONBLOCK)==0,"nonblocking listener");
        }
        std::cerr<<"Waiting for both GLM forwards\n";
        for(auto& host:sockets){
            wait_io(host->fd.get(),POLLIN,deadline);
            clients.emplace_back(::accept(host->fd.get(),nullptr,nullptr));
        }
    }else{
        for(auto& path:names)clients.push_back(dial(path,deadline));
    }
    for(size_t i=0;i<clients.size();++i){
        auto fd=clients[i].get();require(fd>2,"reserve standard descriptors");
        syscheck(!::fcntl(fd,F_SETFL,0)&&!::fcntl(fd,F_SETFD,0),"inherit GLM channel");
        vars[i?"GUFO_MS_GL_CONTROL":"GUFO_MS_GL_LINK"]=std::to_string(fd);
    }
    return clients;
}
}
