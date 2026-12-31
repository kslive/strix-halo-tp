// SPDX-License-Identifier: MIT
#include "verified_profile.hpp"
using namespace st;
namespace vp=st::verified_profile;
int main(){return command([]{
    const auto base=root()/"experiments/verified-drafts";
    auto index=json(base/"profiles.json");
    std::set<Text> inputs,groups,names;
    for(const auto& item:fs::directory_iterator(base/"results")){
        if(item.path().extension()!=".json")continue;
        auto id=str(json(item.path()).at("alias"));
        require(names.insert(id).second,"duplicate result");
        auto recipe=vp::parse(index,id,root());
        groups.insert(str(index.at("aliases").at(id)));
        for(auto& tree:recipe){
            require(json(root()/"engines/lock.json").contains(tree.engine),"unlisted engine");
            for(auto& step:tree.steps)inputs.insert(step.file.lexically_relative(root()).string());
        }
    }
    require(!names.empty() && names.size()==index.at("aliases").size() &&
            groups.size()==index.at("profiles").size() && inputs.size()==index.at("files").size(),"unreferenced data");
    rejects([&]{vp::parse(index,"??",root());});
    rejects([&]{auto m=index;m["version"]=0;vp::parse(m,*names.begin(),root());});
    auto change=[&](auto modify){
        auto m=index;
        auto& tree=m["profiles"]["deepseek"]["gufo-rx4"];
        modify(m,tree);
        rejects([&]{vp::parse(m,"deepseek41-q2-pair",root());});
    };
    change([](Json& m,Json& tree){m["files"][str(tree.at("steps")[0].at("file"))]=Text(64,'0');});
    change([](Json&,Json& tree){tree["steps"][0]["include"]="../bad.cpp";});
    change([](Json&,Json& tree){tree["outputs"]["../escape.hpp"]=Text(64,'0');});
    change([](Json&,Json& tree){tree["steps"][0]["command"]="ignored";});
    change([](Json&,Json& tree){tree["steps"][0]["file"]="experiments/elsewhere";});
    change([](Json&,Json& tree){tree["steps"]=Json::array();});
    change([](Json&,Json& tree){tree["steps"][0]["copy"]="../copy.hpp";});
    change([](Json&,Json& tree){tree["outputs"]["src/.git/config"]=Text(64,'0');});
    TempDir tmp(fs::canonical(fs::temp_directory_path()));
    auto source=tmp.path/"header.hpp";
    write_new(source,"// ok\n");
    auto pin=file_hash(source);
    auto dir=tmp.path/"source";
    fs::create_directory(dir);
    vp::Tree example{"engine",{{source,pin,"header.hpp",""}},{{"header.hpp",pin}}};
    auto no_git=[](const Words&){fail("unexpected tool invocation");};
    vp::apply(example,dir,no_git);
    rejects([&]{vp::apply(example,dir,no_git);});
    fs::remove(dir/"header.hpp");
    fs::create_symlink(source,dir/"header.hpp");
    rejects([&]{vp::apply(example,dir,no_git);});
    fs::remove(dir/"header.hpp");
    fs::remove(source);write_new(source,"// changed\n");
    rejects([&]{vp::apply(example,dir,no_git);});
    require(!fs::exists(dir/"header.hpp"),"unverified header created");
    std::cout<<names.size()<<" profiles and "<<inputs.size()<<" inputs checked\n";
});}
