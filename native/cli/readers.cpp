#include "readers.hpp"
using namespace st;
int main(int argc,char** argv){return command([&]{
    Args args({argv+1,argv+argc},{},{"--ru","--help"});
    if(args.has("--help")){std::cout<<"readers [--ru]\n";return;}
    require(args.positional.empty(),"unexpected arguments");
    std::cout<<reader_table(json(root()/"experiments/gufo-cover/long/runs.json"),args.has("--ru"));
});}
