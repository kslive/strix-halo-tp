// SPDX-License-Identifier: MIT
#include "../../experiments/paired-load/load_trace.hpp"

using namespace st;
int main(int argc,char** argv){
    return command([&]{
        require(argc==4,"usage: load-trace local|shared|audit RANK0_LOG RANK1_LOG");
        for(int i:{2,3}){
            std::error_code ec;
            auto status=fs::symlink_status(argv[i],ec);
            require(!ec && fs::is_regular_file(status),"expected a regular log file");
        }
        constexpr size_t limit=64u<<20;
        auto a=read_file(argv[2],limit),b=read_file(argv[3],limit);
        std::cout<<load_trace::compare(argv[1],a,b).dump()<<'\n';
    });
}
