// SPDX-License-Identifier: MIT
#pragma once
#include "verified_profile.hpp"

namespace st::verified_profile {

// An experiment is a directory in the checked-in manifest, never a path
// supplied to git. Only a single matching patch can define the boundary.
struct Boundary {
    Text engine;
    size_t index;
};
inline Boundary boundary(const Recipe& plan,const fs::path& repo,const Text& experiment,bool through){
    require(identifier(experiment),"invalid experiment name");
    const auto target=repo/"experiments"/experiment;
    std::optional<Boundary> selected;
    for(const auto& tree:plan){
        for(size_t i=0;i<tree.steps.size();++i){
            const auto& step=tree.steps[i];
            if(step.file.parent_path()!=target || !step.copy.empty())continue;
            require(!selected && step.file.extension()==".patch","ambiguous experiment");
            size_t end=i;
            if(through){
                // A step can add headers from other experiment directories.
                // Keep all of them until the next actual patch.
                ++end;
                while(end<tree.steps.size() && !tree.steps[end].copy.empty())++end;
            }
            selected=Boundary{tree.engine,end};
        }
    }
    require(selected.has_value(),"no matching profile patch");
    return *selected;
}

using State=std::map<Text,std::optional<Text>>;
inline State snapshot(const Tree& tree,const fs::path& base){
    State state;
    for(const auto& [rel,digest]:tree.outputs){
        const auto file=base/rel;
        require(source_name(rel) && fs::weakly_canonical(file)==file,"invalid snapshot path");
        if(fs::symlink_status(file).type()==fs::file_type::not_found){
            state.emplace(rel,std::nullopt);
        }else{
            require(fs::is_regular_file(fs::symlink_status(file)),"unexpected output type");
            state.emplace(rel,file_hash(file));
        }
    }
    return state;
}

// Work only inside prepare's new temporary checkout. Verify the complete
// result first, then undo later changes in reverse dependency order. A copy
// can only have created a new file, and it must still have its input hash.
inline void undo(const Step& step,const fs::path& base,const std::function<void(const Words&)>& run_git){
    check_file(step.file,step.digest);
    if(!step.copy.empty()){
        require(source_name(step.copy) && fs::path(step.copy).filename()==step.file.filename(),
                "invalid copied header path");
        const auto target=base/step.copy;
        check_file(target,step.digest);
        require(fs::remove(target),"cannot remove copied header");
        return;
    }
    Words cmd={"apply","--reverse","--whitespace=error"};
    if(!step.include.empty())cmd.push_back("--include="+step.include);
    cmd.push_back(step.file.string());
    auto check=cmd;
    check.insert(check.begin()+1,"--check");
    run_git(check);
    run_git(cmd);
    // The patch must apply again after the reversal.
    cmd[1]="--check";
    run_git(cmd);
}
inline void prepare_before(const Tree& tree,const fs::path& base,size_t cut,
                           const std::function<void(const Words&)>& run_git){
    require(cut<tree.steps.size() && tree.steps[cut].copy.empty(),"expected a patch boundary");
    const auto split=tree.steps.begin()+static_cast<std::ptrdiff_t>(cut);
    const Tree first{tree.engine,{tree.steps.begin(),split},{}};
    const Tree rest{tree.engine,{split,tree.steps.end()},tree.outputs};
    verified_profile::apply(first,base,run_git);
    const auto reference=snapshot(tree,base);
    verified_profile::apply(rest,base,run_git);
    for(auto i=rest.steps.rbegin();i!=rest.steps.rend();++i)undo(*i,base,run_git);
    require(snapshot(tree,base)==reference,"could not reproduce the pre-patch tree");
}
} // namespace st::verified_profile
