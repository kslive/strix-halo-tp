#include "lab.hpp"
using namespace st;
using namespace st::lab;
namespace {
const Words names={"gufo-cover","gufo-prefetch","q8-rows","glm-prefix","glm-q6","gufo-width",
                   "iq3-s","q8-0","strix",Text(q4),
                   "minimax-graphs","dflash-graphs","q397-dense","q397-router",Text(mini)};
void report(const Text& id,const Words& options){
    if(id==mini&&!options.empty()&&options.front()=="footprint"){
        require(options.size()<=2,"footprint [DIRECTORY]");
        footprint(read(id,"inventory.json"),options.size()==2?absolute_path(options.back()):fs::path{},std::cout);return;
    }
    if(!options.empty()&&options.front()=="check"){
        kernel_check(id,{options.begin()+1,options.end()});return;
    }
    if(one_of(id,{"q8-rows","glm-q6"})&&options==Words{"kernels"}){
        kernels(id,read(id,"kernels.json"),std::cout);return;
    }
    require(options.empty()||(id==q4&&options==Words{"rebuild"}),"unexpected arguments");
    if(id=="gufo-width")width();
    else if(one_of(id,{"iq3-s","q8-0"}))csv_report(id,read_file(directory(id)/"timings.csv"),guide(id),std::cout);
    else if(id=="strix")transport(read(id,"transport.json"),std::cout);
    else if(id==q4)rebuild(read(id,"rebuild.json"),read(id,"measurements.json").at("passes").at("two"),std::cout);
    else if(id=="minimax-graphs")mini_graphs(read(id),std::cout);
    else if(id=="dflash-graphs")dflash(read(id),json(model_dir(big)/"measurements.json").at("passes").at("two").at("rows"),
                                      read_file(directory(id)/"steps.csv"),std::cout);
    else if(one_of(id,{"q397-router","q397-dense"}))overlays(id,read(id),std::cout);
    else if(id==mini)budgets(std::cout);
    else validate_trials(id,read(id),std::cout);
}
}
int main(int argc,char** argv){return command([&]{
    require(argc>1,"report EXPERIMENT or report --all");
    Text id=argv[1];
    if(id=="--help"){std::cout<<"report --all | "<<join(names," | ")<<'\n';return;}
    if(id=="--all"){
        require(argc==2,"unexpected arguments");
        for(auto& task:names){std::cout<<"\n["<<task<<"]\n";report(task,{});
            if(task==mini)report(task,{"footprint"});
            if(one_of(task,{"glm-q6","q8-rows"}))report(task,{"kernels"});}
        std::cout<<"\nVerified "<<names.size()<<" experiment groups\n";return;
    }
    require(std::find(names.begin(),names.end(),id)!=names.end(),"unknown group");
    report(id,{argv+2,argv+argc});
});}
