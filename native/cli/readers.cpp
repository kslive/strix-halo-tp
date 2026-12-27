#include "readers.hpp"
using namespace st;
int main(int argc,char** argv){return command([&]{
    Args args({argv+1,argv+argc},{},{"--ru","--short","--help"});
    if(args.has("--help")){std::cout<<"readers [--ru] [--short]\n";return;}
    require(args.positional.empty(),"unexpected arguments");
    if(args.has("--short"))std::cout<<controls_table(json(root()/"experiments/gufo-cover/long/controls.json"),args.has("--ru"));
    else std::cout<<reader_table(json(root()/"experiments/gufo-cover/long/runs.json"),args.has("--ru"));
});}
