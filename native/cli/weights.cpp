#include "weights.hpp"
using namespace st;
int main(int argc,char** argv){return command([&]{
    Args a({argv+1,argv+argc},{"--minimax-draft","--q397-draft","--glm54-set","--glm54-draft"},{"--help"});
    if(a.has("--help")){std::cout<<"weights plan|paths|verify MODEL ROOT [--minimax-draft VARIANT | --q397-draft VARIANT | --glm54-set iq1-m|loop-iq2 --glm54-draft 0..7]\n";return;}
    require(a.positional.size()==3,"expected ACTION MODEL ROOT");
    auto action=a.positional[0],name=a.positional[1];
    require(one_of(action,{"plan","verify","paths"}),"unknown action");
    require((!a.has("--minimax-draft")||name==mini)&&(!a.has("--q397-draft")||name==big),"wrong draft selector");
    auto dir=absolute_path(a.positional[2]);
    require(name==glm54||(!a.has("--glm54-set")&&!a.has("--glm54-draft")),"GLM 5.4 selector on another model");
    Weights w(name,dir,name==glm54?glm54_inputs(a):a.get("--minimax-draft",a.get("--q397-draft")));
    if(action=="paths"){
        for(auto& [key,path]:w.paths)std::cout<<key<<" = "<<path.string()<<'\n';
        return;
    }
    std::cout<<"# "<<w.sources.size()<<" source files, "<<w.size<<" bytes before conversion\n";
    size_t errors=0;
    for(auto& file:w.sources){
        if(action=="plan"){
            std::cout<<"hf download "<<quote(file.repo)<<' '<<quote(file.name)<<" --revision "<<file.revision<<" --local-dir "<<quote(file.directory.string())<<'\n';
        }else{
            auto label=file.path().lexically_relative(dir).string();
            try{file.check(true);std::cout<<"OK "<<label<<'\n';}
            catch(const std::exception& e){++errors;std::cerr<<"FAIL "<<label<<"  "<<e.what()<<'\n';}
        }
    }
    require(!errors,"failed file checks: "+std::to_string(errors));
});}
