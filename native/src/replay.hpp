#pragma once
#include "bench.hpp"
#include "results.hpp"
namespace st::scan {
using Packets=std::vector<Text>;
struct Reference{
    Text line;
    unsigned events=0;
    bool previous=false,done=false;
    unsigned char feed(View chunk);
};
struct Worker{
    Fd fd;
    pid_t pid=-1;
    u32 iterations;
    explicit Worker(const fs::path& path,u32 repetitions=0);
    Worker(const Worker&)=delete;
    ~Worker();
    unsigned char send(View data);
    double time(u32 signature);
    void close();
};
Packets fixture(unsigned n);
Json verify(const fs::path& path);
Json replay(const fs::path& path,const Packets& packets,unsigned rounds,unsigned repeats);
struct Comparison{
    Measurements direct,scanner;
    size_t wins=0;
};
Comparison full_comparison(const Json& records,const Json& reference);
Comparison full_comparison();
void history();
}
