#include "gguf.hpp"
using namespace st;
int main(int argc,char** argv){return command([&]{
    Args a({argv+1,argv+argc},{"--q397-draft"},{"--help"});
    if(a.has("--help")){std::cout<<"derive m31|dblaze|q397 ROOT [--q397-draft q4_k_m|q8_0]\nderive fast inspect|build|check ROOT BUILD\n";return;}
    auto& p=a.positional;
    require(!p.empty()&&(!a.has("--q397-draft")||p[0]=="q397"),"invalid draft option");
    if(p.size()==4&&p[0]=="fast"){convert_q2(p[1],absolute_path(p[2]),absolute_path(p[3]));return;}
    require(p.size()==2,"expected conversion and data root");auto data=absolute_path(p[1]);
    if(p[0]=="m31"){
        auto path=make_mini(data);std::cout<<path.filename().string()<<" "<<fs::file_size(path)<<" "<<file_hash(path)<<'\n';
    }else if(p[0]=="dblaze")make_dblaze(data);
    else if(p[0]=="q397")make_draft(data,a.get("--q397-draft","q4_k_m"));
    else fail("unknown conversion");
});}
