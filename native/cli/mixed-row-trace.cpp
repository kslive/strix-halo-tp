// SPDX-License-Identifier: MIT
#include "../../experiments/paired-rows/mix_graph.hpp"
#include "../../experiments/paired-rows/mix_trace.hpp"

using namespace st;
int main(int argc,char** argv){
    return command([&]{
        require(argc==5,"usage: mixed-row-trace ALIAS local|shared|audit RANK0_LOG RANK1_LOG");
        for(int i:{3,4}){
            std::error_code ec;
            auto status=fs::symlink_status(argv[i],ec);
            require(!ec && fs::is_regular_file(status),"expected a regular log file");
        }
        auto runs=mixed::studies();
        auto it=std::find_if(runs.begin(),runs.end(),[&](const auto& r){return r.alias==argv[1];});
        require(it!=runs.end(),"unknown read profile");
        const auto limit=64u<<20;
        auto a=read_file(argv[3],limit),b=read_file(argv[4],limit);
        std::cout<<mixed::trace(*it,argv[2],a,b).dump()<<'\n';
    });
}
