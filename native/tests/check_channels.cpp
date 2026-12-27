#include "launch.hpp"
#include <future>
#include <thread>
using namespace st;
int main(){return command([]{
    TempDir tmp(".");auto d=tmp.path/"channels",key=tmp.path/"key";
    write_new(key,"fixture");private_file(key,false);
    syscheck(!::chmod(key.c_str(),0640),"chmod");rejects([&]{private_file(key,false);});
    syscheck(!::chmod(key.c_str(),0600),"chmod");
    fs::create_symlink("key",tmp.path/"symlink");rejects([&]{private_file(tmp.path/"symlink",false);});
    fs::create_hard_link(key,tmp.path/"hardlink");rejects([&]{private_file(key,false);});
    fs::create_directory(d);
    syscheck(!::chmod(d.c_str(),0755),"chmod");rejects([&]{private_file(d,true);});
    syscheck(!::chmod(d.c_str(),0700),"chmod");private_file(d,true);
    write_new(d/"control.sock","occupied");
    Env a,b;
    for(auto rank:{"rank0","rank1"})rejects([&]{channels(d,rank,a,1);});
    require(!fs::exists(d/"link.sock")&&read_file(d/"control.sock")=="occupied","overwrote a path");
    fs::remove(d/"control.sock");rejects([&]{channels(d,"rank0",a,0);});
    require(fs::is_empty(d),"listener cleanup on timeout");
    auto listener=std::async(std::launch::async,[&]{return channels(d,"rank0",a,5);});
    for(int i=0;i<500&&!fs::exists(d/"control.sock");++i)std::this_thread::sleep_for(std::chrono::milliseconds(3));
    auto clients=channels(d,"rank1",b,3);auto hosts=listener.get();
    require(a.size()==2&&b.size()==2&&hosts.size()==2&&clients.size()==2&&fs::is_empty(d),"GLM channel count");
    for(int i=0;i<2;++i){
        auto name=i?"GUFO_MS_GL_CONTROL":"GUFO_MS_GL_LINK";
        require(a.at(name)==std::to_string(hosts[i].get())&&b.at(name)==std::to_string(clients[i].get()),"swapped descriptors");
        for(int fd:{hosts[i].get(),clients[i].get()})
            require(::fcntl(fd,F_GETFD)==0&&!(::fcntl(fd,F_GETFL)&O_NONBLOCK),"expected inheritable blocking socket");
        char c=0;auto s=std::to_string(i);
        clients[i].write(s);hosts[i].read(&c,1);require(c==s[0],"channel payload");
        hosts[i].write("x");clients[i].read(&c,1);require(c=='x',"return channel");
    }
});}
