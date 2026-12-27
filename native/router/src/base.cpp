#include "base.hpp"
#include <openssl/rand.h>
namespace station {
Delay deadline(const Json& cfg,View key,Delay fallback){
    if(!cfg.contains(key))return fallback;
    double s=real(cfg.at(key));
    require(s<=86400&&(s>0||(s==0&&one_of(key,{"settle_seconds","sse_keepalive_seconds"}))),"invalid deadline");
    return std::chrono::ceil<Delay>(std::chrono::duration<double>(s));
}
Words arguments(const Json& cfg){
    require(cfg.is_array()&&!cfg.empty(),"missing command");
    Words args;for(auto& part:cfg)args.push_back(safe_string(part));
    require(args.front().starts_with("/"),"expected absolute executable");return args;
}
Text ident(){
    unsigned char data[16]{};
    require(RAND_bytes(data,sizeof(data))==1,"missing entropy");
    constexpr char digits[]="0123456789abcdef";
    Text s;s.reserve(32);for(auto c:data){s.push_back(digits[c>>4]);s.push_back(digits[c&15]);}
    return s;
}
Text owned(const fs::path& file,size_t limit,mode_t mask){
    Fd fd(::open(file.c_str(),O_RDONLY|O_NOFOLLOW|O_NONBLOCK|O_CLOEXEC));
    struct stat s{};syscheck(!::fstat(fd.get(),&s),"stat");
    require(S_ISREG(s.st_mode)&&s.st_uid==getuid()&&!(s.st_mode&mask)&&s.st_size>=0&&u64(s.st_size)<=limit,"unsafe file");
    Text data(size_t(s.st_size),'\0');fd.read(data.data(),data.size());
    char c=0;require(::read(fd.get(),&c,1)==0,"file changed");
    return data;
}
Json config(const fs::path& file){return parse_json(owned(file));}
void private_dir(const fs::path& path){
    struct stat s{};syscheck(!::lstat(path.c_str(),&s),"stat");
    require(S_ISDIR(s.st_mode)&&!(s.st_mode&077)&&s.st_uid==getuid()&&fs::canonical(path)==path,"unsafe directory");
}
void atomic_file(const fs::path& dest,View bytes){
    auto tmp=dest.parent_path()/(".station-"+ident());
    Fd fd(::open(tmp.c_str(),O_WRONLY|O_CREAT|O_EXCL|O_NOFOLLOW|O_CLOEXEC,0600));
    Final cleanup([&]{::unlink(tmp.c_str());});
    fd.write(bytes);syscheck(!::rename(tmp.c_str(),dest.c_str()),"atomic rename");cleanup.enabled=false;
}
Fd lock_file(const fs::path& file){
    Fd fd(::open(file.c_str(),O_CREAT|O_APPEND|O_RDWR|O_CLOEXEC|O_NOFOLLOW|O_NONBLOCK,0600));
    struct stat meta{};syscheck(!::fstat(fd.get(),&meta),"lock stat");
    require(S_ISREG(meta.st_mode)&&meta.st_uid==getuid()&&!(meta.st_mode&0002),"invalid lock");
    return fd;
}
bool try_lock(int fd){
    for(;;){
        if(!::flock(fd,LOCK_EX|LOCK_NB))return true;
        if(errno==EWOULDBLOCK)return false;
        if(errno!=EINTR)syscheck(false,"lock");
    }
}
void nonblock(int fd){
    auto flags=::fcntl(fd,F_GETFL);
    syscheck(flags>=0&&!::fcntl(fd,F_SETFL,flags|O_NONBLOCK)&&!::fcntl(fd,F_SETFD,FD_CLOEXEC),"fcntl");
}
bool readable(int fd){
    pollfd p{fd,POLLIN,0};int n;
    do{n=::poll(&p,1,0);}while(n<0&&errno==EINTR);
    return n!=0;
}
void wait_fd(int fd,short events,At end,const std::function<void()>& check){
    for(;;){
        if(check)check();
        auto delay=remaining(end);
        if(delay<=0ms)throw Timeout();
        pollfd p{fd,events,0};
        int n=::poll(&p,1,static_cast<int>(std::min(delay,check?150ms:60000ms).count()));
        if(n>0){require(!(p.revents&POLLNVAL),"invalid descriptor");return;}
        if(n<0&&errno!=EINTR)syscheck(false,"poll");
    }
}
void send_all(int fd,View data,At end){
    while(!data.empty()){
        if(now()>=end)throw Timeout();
        auto r=::send(fd,data.data(),data.size(),MSG_NOSIGNAL);
        if(r>0){data.remove_prefix(size_t(r));continue;}
        if(r<0&&errno==EINTR)continue;
        if(r<0&&(errno==EAGAIN||errno==EWOULDBLOCK)){wait_fd(fd,POLLOUT,end);continue;}
        fail("send failed");
    }
}
ssize_t receive(int fd,void* dest,size_t bytes,At end,const std::function<void()>& check){
    for(;;){
        if(now()>=end)throw Timeout();
        auto r=::recv(fd,dest,bytes,0);if(r>=0)return r;
        if(errno==EINTR)continue;
        if(errno==EAGAIN||errno==EWOULDBLOCK){wait_fd(fd,POLLIN,end,check);continue;}
        syscheck(false,"receive");
    }
}
Text read_exact(int fd,size_t bytes,At end){
    Text data(bytes,'\0');
    for(size_t n=0;n<bytes;){
        auto r=receive(fd,data.data()+n,bytes-n,end);require(r>0,"unexpected EOF");n+=size_t(r);
    }
    return data;
}
Words lines(View raw){
    std::istringstream input{Text(raw)};Words result;Text line;
    while(std::getline(input,line))result.push_back(line);
    return result;
}
}
