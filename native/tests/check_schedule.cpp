// SPDX-License-Identifier: MIT
#include "schedule.hpp"
using namespace st;
int main() { return command([] {
    auto base = drafts::published();
    auto data = schedule::results();
    auto active = schedule::current(base, data);
    require(active.size() == base.size(), "lost engine");
    for (bool ru:{false,true}) {
        auto table=schedule::additional(data,ru);
        for (const auto& s:data) require(table.find(s.primary.model)!=Text::npos, "lost study");
    }
    for (const auto& study : data) {
        auto bounds=schedule::paired(study.primary);
        const auto& a=study.primary.at("all");
        require(std::abs(bounds.decode - 100*(a.patch.rate()/a.base.rate()-1))<1e-8 &&
                std::abs(bounds.elapsed - a.saved())<1e-8, "wrong denominators");
        rejects([&]{
            auto broken=study.primary;
            broken.parts.erase("tool-task");
            schedule::paired(broken);
        });
        rejects([&]{
            auto broken=study;
            for (auto& [k,p]:broken.primary.parts)
                if (k.ends_with("-task")) p.patch.decode_ms=p.base.decode_ms;
            schedule::require_improvement(broken);
        });
        auto dir = root() / "experiments/block-schedule";
        auto file = study.primary.id + ".json";
        auto primary = json(dir / "results" / file);
        auto depth = json(dir / "depth" / file);
        auto row = std::find_if(active.begin(), active.end(),
                                [&](const auto& p){return p.id == study.primary.id;});
        require(row != active.end() && row->at("all").base.seconds == study.primary.at("all").base.seconds &&
                row->at("all").patch.seconds == study.primary.at("all").patch.seconds, "mixed samples");
        rejects([&]{schedule::current(base, {study, study});});
        rejects([&]{schedule::current({}, {study});});
        rejects([&]{
            auto broken = primary;
            broken["runs"][1]["samples"][12]["patch"]["reason"] = Text(64, '0');
            schedule::compare(broken, depth);
        });
        rejects([&]{
            auto broken = depth;
            broken["runs"][0]["samples"][5]["request"] = Text(64, '1');
            schedule::compare(primary, broken);
        });
        for (auto k : {"AB", "BA", "all", "passed"}) {
            for (bool decode : {false,true}) {
                auto slower = study;
                auto& p = slower.primary.parts.at(k);
                if (decode) p.patch.decode_ms = p.base.decode_ms;
                else p.patch.seconds = p.base.seconds;
                rejects([&]{schedule::require_improvement(slower);});
            }
        }
        auto worse = study;
        auto& p = worse.depth.parts.at("all");
        p.patch.seconds = p.base.seconds + worse.primary.at("all").base.seconds;
        rejects([&]{schedule::require_improvement(worse);});
    }
    std::cout << data.size() << " additional engine comparisons checked\n";
}); }
