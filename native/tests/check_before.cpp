// SPDX-License-Identifier: MIT
#include "before.hpp"
using namespace st;
namespace vp=st::verified_profile;
using WordsList=std::vector<Words>;

int main(){return command([]{
    const auto index=json(root()/"experiments/verified-drafts/profiles.json");
    size_t entries=0;
    for(const auto& id:keys(index.at("aliases"))){
        const auto recipe=vp::parse(index,id,root());
        const auto cut=vp::boundary(recipe,root(),"verified-drafts",false);
        const auto after=vp::boundary(recipe,root(),"verified-drafts",true);
        require(cut.engine==after.engine && cut.index<after.index,"invalid experiment range");
        size_t matches=0;
        for(const auto& t:recipe){
            if(t.engine!=cut.engine)continue;
            const auto& step=t.steps.at(cut.index);
            require(step.file.parent_path()==root()/"experiments/verified-drafts" &&
                    step.file.extension()==".patch" && step.copy.empty(),"wrong boundary");
            require(after.index<=t.steps.size(),"past final step");
            for(size_t j=cut.index+1;j<after.index;++j)
                require(!t.steps[j].copy.empty(),"skipped patch");
            if(after.index<t.steps.size())require(t.steps[after.index].copy.empty(),"missed header");
            ++matches;
        }
        require(matches==1,"wrong number of selected source trees");
        ++entries;
        for(const auto& bad:{"","..","other","verified-drafts/","/tmp","../verified-drafts"})
            rejects([&]{vp::boundary(recipe,root(),bad,false);});
        auto ambiguous=recipe;
        ambiguous.insert(ambiguous.end(),recipe.begin(),recipe.end());
        rejects([&]{vp::boundary(ambiguous,root(),"verified-drafts",true);});
    }
    require(entries==8,"incomplete baseline coverage");

    TempDir tmp(fs::canonical(fs::temp_directory_path()));
    const auto dir=tmp.path/"out";
    const auto header=tmp.path/"example.hpp",src=dir/"example.hpp";
    fs::create_directory(dir);
    write_new(header,"// unchanged\n");
    const vp::Step copy{header,file_hash(header),"example.hpp",""};
    const vp::Tree example{"engine",{copy},{{"example.hpp",copy.digest}}};
    const auto no_git=[](const Words&){fail("unexpected tool invocation");};
    const auto empty=vp::snapshot(example,dir);
    rejects([&]{vp::prepare_before(example,dir,0,no_git);});
    rejects([&]{vp::prepare_before(example,dir,1,no_git);});
    vp::apply(example,dir,no_git);
    require(vp::snapshot(example,dir)!=empty,"created file not detected");
    vp::undo(copy,dir,no_git);
    require(vp::snapshot(example,dir)==empty,"copy not reversed");
    fs::create_symlink(header,src);
    rejects([&]{vp::snapshot(example,dir);});
    rejects([&]{vp::undo(copy,dir,no_git);});
    require(fs::is_symlink(src) && fs::remove(src),"symlink changed");
    write_new(src,"// modified\n");
    rejects([&]{vp::undo(copy,dir,no_git);});
    require(fs::is_regular_file(src),"modified file removed");

    const auto patch=tmp.path/"unit.patch";
    write_new(patch,"// test input\n");
    const vp::Step unit{patch,file_hash(patch),{},"part.cpp"};
    WordsList calls;
    vp::undo(unit,dir,[&](const Words& a){calls.push_back(a);});
    const auto p=patch.string();
    require(calls==WordsList{
        {"apply","--check","--reverse","--whitespace=error","--include=part.cpp",p},
        {"apply","--reverse","--whitespace=error","--include=part.cpp",p},
        {"apply","--check","--whitespace=error","--include=part.cpp",p}},
        "wrong reverse order or lost file selector");

    std::cout<<entries<<" profiles with a unique baseline and verified reversal checks\n";
});}
