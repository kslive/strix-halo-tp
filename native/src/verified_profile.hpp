// SPDX-License-Identifier: MIT
#pragma once
#include "weights.hpp"
namespace st::verified_profile {
struct Step {
    fs::path file;
    Text digest, copy, include;
};
struct Tree {
    Text engine;
    std::vector<Step> steps;
    std::map<Text,Text> outputs;
};
using Recipe=std::vector<Tree>;

inline bool source_name(View name) {
    return relative_name(name) && name.find("/.")==name.npos;
}
inline void check_file(const fs::path& path,const Text& expected) {
    require(fs::canonical(path)==path && fs::is_regular_file(path) && file_hash(path)==expected,
            "source mismatch: "+path.filename().string());
}
inline Recipe parse(const Json& index,const Text& id,const fs::path& repo) {
    require(count(index.at("version"))==1 && identifier(id) &&
            index.at("aliases").contains(id),"unknown profile or format");
    auto variant=str(index.at("aliases").at(id));
    const auto& group=index.at("profiles").at(variant);
    const auto& hashes=index.at("files");
    require(identifier(variant) && group.is_object() && !group.empty() && hashes.is_object(),"invalid profile");
    Recipe result;
    size_t count_steps=0;
    for(const auto& name:keys(group)){
        require(identifier(name) && name!="." && name!="..","invalid engine id");
        Tree tree{name,{},{}};
        const auto& data=group.at(name);
        const auto& outputs=data.at("outputs");
        const auto& steps=data.at("steps");
        require(outputs.is_object() && steps.is_array() && steps.empty()==outputs.empty(),"incomplete profile");
        for(const auto& rel:keys(outputs)){
            auto h=str(outputs.at(rel));
            require(source_name(rel) && is_hash(h,64),"invalid output name or digest");
            tree.outputs.emplace(rel,std::move(h));
        }
        for(const auto& item:steps){
            auto rel=str(item.at("file"));
            require(source_name(rel) && rel.starts_with("experiments/"),"invalid input");
            auto h=str(hashes.at(rel));
            require(is_hash(h,64),"invalid input digest");
            auto input=repo/rel;
            check_file(input,h);
            Text copy=getstr(item,"copy"),include=getstr(item,"include");
            require(item.is_object() && item.size()==1u+unsigned(!copy.empty()||!include.empty()),"unexpected step");
            if(!copy.empty()){
                require(include.empty() && rel.ends_with(".hpp") && fs::path(copy).filename()==input.filename() &&
                        tree.outputs.contains(copy) && tree.outputs.at(copy)==h,"invalid header destination");
            }else{
                require(rel.ends_with(".patch") && (include.empty()||tree.outputs.contains(include)),"invalid patch selector");
            }
            tree.steps.push_back({input,h,copy,include});
            ++count_steps;
        }
        result.push_back(std::move(tree));
    }
    require(count_steps>0,"empty profile");
    return result;
}
inline void apply(const Tree& tree,const fs::path& base,const std::function<void(const Words&)>& run_git) {
    for(const auto& step:tree.steps){
        check_file(step.file,step.digest);
        if(!step.copy.empty()){
            auto dest=base/step.copy;
            require(fs::canonical(dest.parent_path())==dest.parent_path() &&
                    fs::symlink_status(dest).type()==fs::file_type::not_found,"header would overwrite an existing file");
            require(fs::copy_file(step.file,dest),"copy profile header");
            check_file(dest,step.digest);
            continue;
        }
        Words args={"apply","--whitespace=error"};
        if(!step.include.empty())args.push_back("--include="+step.include);
        args.push_back(step.file.string());
        auto test=args;
        test.insert(test.begin()+1,"--check");
        run_git(test);
        run_git(args);
        test.insert(test.begin()+1,"--reverse");
        run_git(test);
    }
    for(const auto& [rel,digest]:tree.outputs)check_file(base/rel,digest);
}
} // namespace st::verified_profile
