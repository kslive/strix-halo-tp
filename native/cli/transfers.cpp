#include "transfers.hpp"
using namespace st;
int main(int argc,char** argv){return command([&]{
    Args args({argv+1,argv+argc},{},{"--ru","--help"});
    if(args.has("--help")){std::cout<<"transfers [--ru]\n";return;}
    require(args.positional.empty(),"unexpected arguments");
    std::cout<<transfer_table(json(root()/"experiments/strix-control/runs.json"),args.has("--ru"));
});}
