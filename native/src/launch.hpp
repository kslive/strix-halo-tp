#pragma once
#include "weights.hpp"
namespace st {
struct Launch{
    Args args;
    Text model,role,engine,rail;
    fs::path data,build,rocm,binary,sockets;
    Words argv,markers;
    Env vars;
    bool pair=false;
    explicit Launch(Words words,bool pair_format=false);
    Text preview()const;
    void check()const;
    [[noreturn]] void exec();
private:
    void overrides();
    void read_ahead();
    bool flash_snapshots() const;
    void llama_options();
};
Text endpoints(View nic,View a,View b);
void private_file(const fs::path& path,bool dir);
std::vector<Fd> channels(const fs::path& dir,View role,Env& vars,int seconds=180);
}
