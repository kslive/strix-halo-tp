// SPDX-License-Identifier: MIT
#pragma once
#include "measurements.hpp"
#include "../field-transfer/engine.hpp"

namespace st::repeated_edits {
inline drafts::List latest(drafts::List rows){
    const auto run=published();
    check_gate(totals(run));
    const auto study=field_transfer::verify_engine(run,json(root()/"experiments/repeated-edits/results/deepseek.json"));
    auto it=std::find_if(rows.begin(),rows.end(),[](const auto& r){return r.id=="deepseek";});
    require(it!=rows.end()&&it->id==study.id&&it->model==study.model,"unknown engine");
    *it=study;
    return rows;
}
} // namespace st::repeated_edits
