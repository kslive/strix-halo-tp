// SPDX-License-Identifier: MIT
#pragma once
#include "profiles.hpp"
#include "../field-transfer/engine.hpp"

namespace st::edit_cursor {
inline auto directory(){return root()/"experiments/edit-cursor";}
inline Text name(const StudyProfile& profile){return Text(profile.id)+".json";}
inline field_transfer::Set read(const StudyProfile& profile){
    const auto run=repeated_edits::read_paired_study(json(directory()/name(profile)),profile);
    repeated_edits::check_gate(repeated_edits::totals(run));
    return run;
}
inline drafts::List latest(drafts::List engines){
    std::set<Text> seen;
    for(const auto& p:series){
        const auto run=read(p);
        const auto report=field_transfer::verify_engine(run,json(directory()/"results"/name(p)));
        auto target=std::find_if(engines.begin(),engines.end(),[&](const auto& k){return k.id==p.id;});
        require(target!=engines.end()&&report.id==p.id&&report.model==target->model&&
                report.model==p.title&&seen.insert(Text(p.id)).second,"unknown or repeated engine");
        *target=report;
    }
    return engines;
}
} // namespace st::edit_cursor
