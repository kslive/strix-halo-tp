// SPDX-License-Identifier: MIT
#pragma once
#include "followup.hpp"
#include <random>

namespace st::sampled_rows {
inline PairedEdits matched_edits(const Json& proof,const Text& expected) {
    const auto& starts=proof.at("starts");
    require(proof.size()==2 && starts.is_array() && starts.size()==2,"missing paired streams");
    std::set<std::uint64_t> seen;
    size_t index=0;
    for(unsigned seed:{7141u,13009u}){
        const auto& p=starts.at(index++);
        std::mt19937_64 random(seed);
        Text values;
        // First initialization belongs to warm-up and is excluded from timing.
        for(int j=1;j<=37;++j){
            const auto v=random();
            require(seen.insert(v).second,"starting states must be distinct");
            values+=std::to_string(j)+" "+std::to_string(v)+"\n";
        }
        const auto match=sha256(values);
        require(p.size()==3 && count(p.at("sequence"))==seed && p.at("control")==match &&
                p.at("trial")==match,"wrong stream initialization");
    }
    const auto rows=followup(proof.at("edits"),expected,0);
    const auto& totals=rows.at("all");
    require(totals.same==72 && totals.cache==72,"matched edits differ");
    return rows;
}
inline Text paired(const Results& models,bool ru) {
    Text out=ru?"| Модель | Пары | Совпало | Верно | A → B, с | Изменение | Движок, ток/с |\n":
                "| Model | Pairs | Identical | Passed | A → B, s | Change | Engine, tok/s |\n";
    out+="| :-- | :-- | --: | --: | --: | --: | --: |\n";
    const auto base=root()/"experiments/sampled-rows";
    for(const auto& model:models){
        const auto file=model.id+".json";
        const auto proof=json(base/"paired"/file);
        const auto matched=matched_edits(proof,str(json(base/"live"/file).at("alias")));
        const auto independent=json(base/"edits"/(model.id+"-0.json"));
        const auto& rows=proof.at("edits").at("exercises");
        for(size_t i=0;i<rows.size();++i){
            const auto& saved=independent.at("exercises").at(i);
            for(auto key:{"task","group","seed","request","prompt"})
                require(rows.at(i).at(key)==saved.at(key),"different input between studies");
        }
        for(const auto key:{"all","AB","BA"}){
            const auto& p=matched.at(key);
            const Text group=Text(key)=="all"?(ru?"Все":"All"):key;
            out+="| "+model.model+" | "+group+" | "+std::to_string(p.same)+"/"+std::to_string(p.count)+
                " | "+std::to_string(p.a.passed)+" | "+num(p.a.wall,ru)+" → "+num(p.b.wall,ru)+
                " | "+unit(p.wall_pct(),ru)+" | "+num(p.a.rate(),ru)+" → "+num(p.b.rate(),ru)+" |\n";
        }
    }
    return out;
}
} // namespace st::sampled_rows
