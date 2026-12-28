// SPDX-License-Identifier: MIT
#include "ahead_report.hpp"
using namespace st;
int main(int argc,char** argv){
    return command([&]{
        const View mode=argc==2?argv[1]:"";
        require(argc<=2 && one_of(mode,{"","--json","--ru","--check"}),"ahead [--json|--ru|--check]");
        const auto folder=root()/"experiments/read-ahead";
        auto report=ahead_report(json(folder/"runs.json"));
        if (mode=="--json") std::cout<<report.dump(2)<<'\n';
        else if (mode=="--check") {
            require(json(folder/"summary.json")==report,"mismatch in summary");
            std::cout<<count(report.at("runs"))<<" runs, "<<count(report.at("responses"))<<" responses\n";
        } else std::cout<<ahead_table(report,mode=="--ru");
    });
}
