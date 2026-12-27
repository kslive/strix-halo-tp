#include "serving.hpp"
using namespace st;
int main(int argc,char** argv){return command([&]{
    Args args({argv+1,argv+argc},{},{"--ru","--help"});
    if(args.has("--help")){std::cout<<"serving [--ru]\n";return;}
    require(args.positional.empty(),"unexpected arguments");
    auto data=json(root()/"experiments/serving/streams.json");
    auto report=serving::render(pages::models(),data,args.has("--ru"));
    auto devices=serving::hardware(pages::models(),json(root()/"experiments/serving/devices.json"),args.has("--ru"));
    std::cout<<devices<<'\n'<<report.speeds<<'\n'<<report.split<<"\n"<<report.answers<<" streams, "
             <<report.matches<<'/'<<report.comparisons<<" matched repeats\n";
});}
