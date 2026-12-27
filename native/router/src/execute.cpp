#include "base.hpp"
#ifdef __APPLE__
#include <crt_externs.h>
#else
extern char** environ;
#endif
namespace station {
Exec execute(Words args,Delay timeout,bool check,size_t limit,const Env& extra){
    auto end=now()+timeout;
    require(!args.empty()&&fs::path(args.at(0)).is_absolute()&&timeout.count()>0,"bad management command");
    std::vector<char*> argv;
    for(auto& a:args){require(a.find('\0')==Text::npos,"bad argument");argv.push_back(a.data());}
    argv.push_back(nullptr);
#ifdef __APPLE__
    char** variables=*_NSGetEnviron();
#else
    char** variables=environ;
#endif
    std::vector<char*> child;
    Words envs;
    if(!extra.empty()){
        for(auto& [key,value]:extra){
            require(identifier(key)&&value.find('\0')==Text::npos,"bad environment");
            envs.push_back(key+"="+value);
        }
        for(char** p=variables;*p;++p){
            View s(*p);if(!extra.contains(Text(s.substr(0,s.find('=')))))child.push_back(*p);
        }
        for(auto& v:envs)child.push_back(v.data());
        child.push_back(nullptr);variables=child.data();
    }
    int fds[2];
#ifdef __linux__
    syscheck(!::pipe2(fds,O_CLOEXEC),"pipe");
#else
    syscheck(!::pipe(fds),"pipe");::fcntl(fds[1],F_SETFD,FD_CLOEXEC);
#endif
    Fd input(fds[0]),writer(fds[1]);nonblock(input.get());
    posix_spawn_file_actions_t actions;
    require(!posix_spawn_file_actions_init(&actions),"spawn init");
    Final cleanup([&]{posix_spawn_file_actions_destroy(&actions);});
    require(!posix_spawn_file_actions_addopen(&actions,STDIN_FILENO,"/dev/null",O_RDONLY,0)&&
            !posix_spawn_file_actions_addopen(&actions,STDERR_FILENO,"/dev/null",O_WRONLY,0)&&
            !posix_spawn_file_actions_adddup2(&actions,writer.get(),STDOUT_FILENO)&&
            !posix_spawn_file_actions_addclose(&actions,input.get())&&
            !posix_spawn_file_actions_addclose(&actions,writer.get()),"spawn redirection");
    pid_t pid=-1;auto e=posix_spawn(&pid,argv.front(),&actions,nullptr,argv.data(),variables);
    if(e)throw std::system_error(e,std::generic_category(),"spawn");
    writer=Fd();
    Final stop([&]{::kill(pid,SIGKILL);while(::waitpid(pid,nullptr,0)<0&&errno==EINTR){}});
    Text output;
    char data[16384];
    for(;;){
        if(now()>=end)throw Timeout();
        auto n=::read(input.get(),data,sizeof data);
        if(n==0)break;
        if(n<0){
            if(errno==EINTR)continue;
            if(errno==EAGAIN||errno==EWOULDBLOCK){wait_fd(input.get(),POLLIN,end);continue;}
            syscheck(false,"pipe read");
        }
        require(size_t(n)<=limit-output.size(),"management output too large");output.append(data,size_t(n));
    }
    int status=0;
    for(;;){
        auto r=::waitpid(pid,&status,WNOHANG);
        if(r==pid){stop.enabled=false;break;}
        if(r<0&&errno!=EINTR){stop.enabled=false;syscheck(false,"wait");}
        if(now()>=end)throw Timeout();
        pause_until(end,2ms);
    }
    int code=WIFEXITED(status)?WEXITSTATUS(status):128+WTERMSIG(status);
    require(!check||code==0,"management command failed");
    return {code,std::move(output)};
}
}
