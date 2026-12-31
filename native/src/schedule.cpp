// SPDX-License-Identifier: MIT
#include "schedule.hpp"
#include <random>
#include <sstream>

namespace st::schedule {
Comparison compare(const Json& primary, const Json& depth) {
    auto first = drafts::verify(primary);
    auto longer = drafts::verify_depth(depth);
    require(first.id == longer.id && first.model == longer.model, "different engines");
    require(first.at("all").n == 56 && longer.at("all").n == 7, "need 56 + 7 paired requests");
    require(primary.at("runs").at(0).at("seed") == depth.at("runs").at(0).at("seed"),
            "extra requests belong to the first run");
    return {std::move(first), std::move(longer)};
}

Estimate paired(const drafts::Study& primary, bool sampling) {
    // Keep both directions and all sampling modes for a task together.
    // For identical output lengths the rate ratio is inverse decode time.
    struct Cost {
        double base_decode=0, patch_decode=0, base_s=0, patch_s=0;
        void add(const drafts::Pair& p) {
            base_decode += p.base.decode_ms; patch_decode += p.patch.decode_ms;
            base_s += p.base.seconds; patch_s += p.patch.seconds;
        }
        double rate() const { return 100 * (base_decode / patch_decode - 1); }
        double saved() const { return 100 * (1 - patch_s / base_s); }
    };
    std::map<Text,size_t> repeats;
    if(sampling){
        std::istringstream input(read_file(root()/"experiments/block-schedule/sdk.txt"));
        Text entry;
        require((input>>entry) && entry=="T_warm","missing sampling warm-up");
        while(input>>entry){
            require(entry.size()>2 && entry[1]=='_', "missing sampling code");
            repeats[entry.substr(2)+"-task"]+=2;
        }
        require(repeats.size()==16,"incomplete sampling groups");
    }
    std::vector<const drafts::Pair*> tasks;
    Cost total;
    for (const auto& [key,p] : primary.parts) {
        if (!key.ends_with("-task")) continue;
        const size_t expected=sampling?repeats.at(key):2;
        require(p.n == expected && p.base.tokens == p.patch.tokens && p.base.seconds > 0 &&
                p.patch.seconds > 0 && p.base.decode_ms > 0 && p.patch.decode_ms > 0,
                "missing paired times");
        tasks.push_back(&p);
        total.add(p);
    }
    require(tasks.size() == (sampling?16:28), "incomplete task groups");
    // Uniform task indices by rejection. Avoid implementation-defined distributions.
    std::mt19937 rng(107547);
    auto pick = [&] {
        unsigned n;
        do n = static_cast<unsigned>(rng() & 31u); while (n >= tasks.size());
        return n;
    };
    constexpr size_t count = 10000;
    std::vector<double> rates(count), savings(count);
    for (size_t i=0; i<count; ++i) {
        Cost sample;
        for (size_t j=0; j<tasks.size(); ++j) sample.add(*tasks[pick()]);
        rates[i]=sample.rate(); savings[i]=sample.saved();
    }
    auto interval = [](auto& v) {
        std::sort(v.begin(),v.end());
        return Bounds{v[v.size()/40],v[v.size()-1-v.size()/40]};
    };
    return {total.rate(),total.saved(),interval(rates),interval(savings)};
}

Text additional(const std::vector<Comparison>& measured, bool ru) {
    auto number = [ru](double x) {
        auto s=fixed(x,2);
        if (ru) std::replace(s.begin(),s.end(),'.',',');
        return s;
    };
    auto span = [&](double value, Bounds b) {
        return number(value)+"% ["+number(b.low)+"% … "+number(b.high)+"%]";
    };
    std::ostringstream s;
    s << (ru ? "| Модель | Прирост генерации, 95% | Экономия времени, 95% | Ещё 7 задач, с | Прошли | Всего 63, с |\n"
             : "| Model | Decode gain, 95% | Time saved, 95% | Extra 7, s | Passed | All 63, s |\n")
      << "| :-- | --: | --: | --: | --: | --: |\n";
    for (auto& pair:measured) {
        auto est=paired(pair.primary);
        const auto& a=pair.primary.at("all");
        const auto& d=pair.depth.at("all");
        s << "| [" << pair.primary.model << "](depth/" << pair.primary.id << ".json) | "
          << span(est.decode,est.rate) << " | " << span(est.elapsed,est.saved) << " | "
          << number(d.base.seconds) << " → " << number(d.patch.seconds)
          << " | " << d.ok << "/" << d.n << " | " << number(a.base.seconds+d.base.seconds)
          << " → " << number(a.patch.seconds+d.patch.seconds) << " |\n";
    }
    return s.str();
}

void require_improvement(const Comparison& study) {
    // Account for mistakes in the aggregate and check passing requests separately.
    for (auto k : {"AB", "BA", "all", "passed"}) {
        const auto& p = study.primary.at(k);
        require(p.n && p.base.tokens == p.patch.tokens && p.patch.seconds < p.base.seconds &&
                p.patch.decode_ms < p.base.decode_ms, "inconsistent speedup on " + Text(k));
    }
    require(paired(study.primary).rate.low > 0, "decode interval includes zero");
    const auto& a = study.primary.at("all");
    const auto& d = study.depth.at("all");
    require(d.base.tokens == d.patch.tokens &&
            a.patch.seconds + d.patch.seconds < a.base.seconds + d.base.seconds &&
            a.patch.decode_ms + d.patch.decode_ms < a.base.decode_ms + d.base.decode_ms,
            "no overall gain including longer requests");
}

std::vector<Comparison> results() {
    std::vector<Comparison> out;
    auto dir = root() / "experiments/block-schedule";
    auto names = [&](View sub) {
        std::set<Text> files;
        for (auto& f : fs::directory_iterator(dir / Text(sub))) {
            require(!f.is_symlink() && f.is_regular_file() && f.path().extension() == ".json",
                    "expected JSON files");
            files.insert(f.path().filename().string());
        }
        return files;
    };
    auto files = names("results");
    require(!files.empty() && files == names("depth"), "incomplete measurements");
    for (auto& key : files) {
        auto record = compare(json(dir / "results" / key), json(dir / "depth" / key));
        require(key == record.primary.id + ".json", "model name mismatch");
        require_improvement(record);
        out.push_back(std::move(record));
    }
    return out;
}

drafts::List current(const drafts::List& original, const std::vector<Comparison>& measured) {
    auto records = original;
    std::set<Text> seen;
    for (auto& test : measured) {
        const auto& update = test.primary;
        auto found = std::find_if(records.begin(), records.end(),
                                  [&](const auto& p) { return p.id == update.id; });
        require(seen.insert(update.id).second && found != records.end() &&
                found->model == update.model, "unknown or repeated block result");
        // Both columns of this row must come from the same paired comparison.
        *found = update;
    }
    return records;
}
} // namespace st::schedule
