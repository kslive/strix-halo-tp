// SPDX-License-Identifier: MIT
// Recompute matched, one-stream measurements from the two timestamps per response.
#include "ahead_report.hpp"
#include "bench.hpp"
#include "weights.hpp"
#include <array>
#include <set>

namespace st {
namespace {
constexpr View dense="qwen38-27b", quality="qwen38-flash-next-q4";
struct Row {
    Text task,finish,digest;
    u64 prompt,tokens;
    double first,last;
    int passed;
    std::optional<u64> cached{};
};
struct Run {
    Text model,profile,suite;
    std::vector<Row> rows;
};
bool safe_name(View v){
    return !v.empty() && v.size()<=64 && v.find_first_not_of("abcdefghijklmnopqrstuvwxyz0123456789-")==View::npos;
}
bool graded(View suite){return one_of(suite,{"smoke","quality"});}
Text series(View suite){
    if (one_of(suite,{"short-forward","short-reverse","speed"})) return "short";
    if (one_of(suite,{"cross-forward","cross-reverse"})) return "holdout";
    if (one_of(suite,{"long-forward","long-reverse"})) return "long";
    require(graded(suite),"unknown suite");return Text(suite);
}
Run parse_run(const Suite& suite,const Json& v,const Json& profiles){
    Run r{str(v.at("model")),str(v.at("profile")),str(v.at("suite")),{}};
    const auto& rows=v.at("rows");
    const bool has_cache=v.contains("cached");
    require(v.size()==(has_cache?5u:4u) && rows.is_array() && profiles.at(r.model).contains(r.profile),"invalid run");
    if (has_cache)
        require(v.at("cached").is_array() && v.at("cached").size()==rows.size(),"incomplete cache data");
    require(one_of(r.model,{fast,quality,q4,uncensored,muse,dense,glm}),"unknown model");
    const auto family=r.model==glm?"glm":r.model==muse?"muse":"qwen";
    auto kind=series(r.suite);
    auto plan=suite.plan(r.model,family,kind=="short"?"speed":r.suite,0);
    require(!plan.empty() && plan.front().at("task")=="warm","missing warmup");
    plan.erase(plan.begin());
    if (kind=="short" && r.suite!="speed") {
        require(plan.size()==10 || plan.size()==20,"short prompt count");
        if (plan.size()==20) plan.resize(10);
        if (r.suite=="short-reverse") std::reverse(plan.begin(),plan.end());
    }
    require(!plan.empty() && rows.size()==plan.size(),"incomplete run");
    for (size_t i=0;i<rows.size();++i) {
        const auto& a=rows.at(i);
        const auto& request=plan.at(i);
        require(a.is_array() && a.size()==9 && request.at("task")==a.at(0),"task or row layout");
        const auto limit=count(request.at("body").at("max_tokens"));
        Row row{str(a.at(0)),str(a.at(5)),str(a.at(6)),count(a.at(1)),count(a.at(2)),real(a.at(3)),real(a.at(4)),-1};
        require(is_hash(row.digest,64) && row.prompt && row.tokens && row.tokens<=limit &&
                row.first>0 && row.last>=row.first && row.last<3600 &&
                one_of(row.finish,{"length","stop","tool_calls"}),"bad measurement");
        const auto reasons=count(a.at(8));
        if (graded(kind)) {
            require(a.at(7).is_boolean(),"missing grade");
            row.passed=a.at(7).get<bool>();
        } else {
            require(a.at(7).is_null() && reasons==0 && row.tokens>1 && row.last>row.first &&
                    ((row.tokens==limit && row.finish=="length") ||
                     (one_of(kind,{"holdout","long"}) && row.finish=="stop")),"wrong decode budget or stop");
        }
        if (has_cache && !v.at("cached").at(i).is_null()) {
            row.cached=count(v.at("cached").at(i));
            require(*row.cached<=row.prompt,"cache exceeds prompt");
        }
        r.rows.push_back(std::move(row));
    }
    return r;
}
double rounded(double x){return std::round(x*1e6)/1e6;}
struct Stats {
    std::vector<double> rates,latencies;
    u64 tokens=0;
    double seconds=0;
    std::array<size_t,2> score{};
    u64 reported=0, cached=0, full=0;
    void add(const Row& r,size_t index){
        latencies.push_back(1e3*r.first);
        if (r.cached) {
            ++reported;
            cached+=*r.cached;
            full+=*r.cached==r.prompt;
        }
        if (r.passed>=0) score.at(index>=24)+=r.passed;
        else {
            tokens+=r.tokens-1;
            seconds+=r.last-r.first;
            rates.push_back((r.tokens-1)/(r.last-r.first));
        }
    }
    double pool() const {require(seconds>0,"empty decode");return tokens/seconds;}
    Json report() const {
        Json obj={{"first_ms",rounded(median(latencies))}};
        if (reported) obj["cache"]={{"reported",reported},{"full",full},{"tokens",cached}};
        if (rates.empty()) obj["passed"]=score;
        else {
            obj["median"]=rounded(median(rates));
            obj["pooled"]=rounded(pool());
        }
        return obj;
    }
};
}

Json ahead_report(const Json& data){
    require(data.size()==4 && data.at("format")==1 &&
            data.at("columns")==Json::array({"task","prompt","tokens","first","last","finish","digest","pass","reason_chars"}),
            "unsupported table format");
    const auto profiles=json(root()/"experiments/read-ahead/profiles.json");
    const auto& captures=data.at("runs");
    const auto& comparisons=data.at("comparisons");
    require(captures.is_object() && !captures.empty() && comparisons.is_array() && !comparisons.empty(),"empty input");
    Suite suite;
    std::map<Text,Run> runs;
    size_t rows=0;
    for (const auto& [id,v]:captures.items()) {
        require(safe_name(id),"invalid run id");
        auto r=parse_run(suite,v,profiles);
        rows+=r.rows.size();
        require(runs.emplace(id,std::move(r)).second,"duplicate run");
    }
    auto summaries=Json::array();
    std::set<Text> used;
    for (const auto& c:comparisons) {
        const auto& before=c.at("before");const auto& after=c.at("after");
        auto stage=str(c.at("stage"));
        require(c.size()==3 && one_of(stage,{"sweep","repeat","verify","reload","api","combine"}) &&
                before.is_array() && !before.empty() && after.is_array() && before.size()==after.size(),"unpaired runs");
        const auto& reference=runs.at(str(before.front()));
        const auto& candidate=runs.at(str(after.front()));
        const auto kind=series(reference.suite);
        Json result={{"model",reference.model},{"stage",stage},{"suite",kind},
                     {"from",reference.profile},{"to",candidate.profile}};
        Stats a,b;size_t n=0,same=0,wins=0,same_verdict=0;
        // A reversed pass contains the same prompts. Drop both occurrences
        // together to show how much a single prompt can affect the result.
        std::map<Text,std::array<Stats,2>> prompts;
        std::set<Text> local;
        for (size_t i=0;i<before.size();++i) {
            const auto one=str(before.at(i)),two=str(after.at(i));
            require(local.insert(one).second && local.insert(two).second,"same run twice in one comparison");
            used.insert(one);used.insert(two);
            const auto& x=runs.at(one);const auto& y=runs.at(two);
            require(x.model==reference.model && y.model==x.model && x.profile==reference.profile &&
                    y.profile==candidate.profile && x.suite==y.suite && series(x.suite)==kind &&
                    x.rows.size()==y.rows.size(),"incompatible runs");
            if(stage=="combine"){
                require(before.size()==2 && x.suite==(i?"short-reverse":"short-forward") &&
                        x.profile=="base" && y.profile!="base" && x.rows.size()==10,
                        "expected both orders in the combined-settings control");
            }
            if(stage=="reload"){
                require(x.suite=="speed"&&x.profile=="base"&&y.profile!="base"&&
                        x.rows.size()==(x.model==muse?10U:20U)&&before.size()<=2,"unexpected fresh session comparison");
            }
            for (size_t j=0;j<x.rows.size();++j) {
                const auto& u=x.rows.at(j);const auto& v=y.rows.at(j);
                require(u.task==v.task && u.prompt==v.prompt,"different prompts");
                a.add(u,j);b.add(v,j);
                same+=u.digest==v.digest && u.finish==v.finish && u.tokens==v.tokens;
                if (graded(kind)) {
                    same_verdict+=u.passed==v.passed;
                } else {
                    wins+=b.rates.back()>a.rates.back();
                    auto& bucket=prompts[u.task];
                    bucket[0].add(u,j);bucket[1].add(v,j);
                }
                ++n;
            }
        }
        result["n"]=n;result["matched"]=same;
        if (graded(kind)) result["same_verdict"]=same_verdict;
        result["control"]=a.report();result["candidate"]=b.report();
        if (!graded(kind)) {
            result["wins"]=wins;result["delta_pct"]=rounded(100*(b.pool()/a.pool()-1));
            require(prompts.size()>1,"not enough distinct tasks");
            std::vector<double> changes;
            size_t won=0;
            for (const auto& entry:prompts) {
                const auto& group=entry.second;
                auto without=[](const Stats& all,const Stats& part){
                    require(all.tokens>part.tokens && all.seconds>part.seconds,"invalid contribution");
                    return (all.tokens-part.tokens)/(all.seconds-part.seconds);
                };
                changes.push_back(100*(without(b,group[1])/without(a,group[0])-1));
                won+=group[1].pool()>group[0].pool();
            }
            const auto [low,high]=std::minmax_element(changes.begin(),changes.end());
            result["omit_one_prompt_pct"]=Json::array({rounded(*low),rounded(*high)});
            result["prompts"]=prompts.size();result["prompts_won"]=won;
        }
        summaries.push_back(std::move(result));
    }
    require(used.size()==runs.size(),"unreferenced data");
    return {{"runs",runs.size()},{"responses",rows},{"comparisons",summaries}};
}

Text ahead_table(const Json& report,bool ru){
    Text output;
    for (bool checks:{false,true}) {
        output+=checks?(ru?"\n| Модель | Серия | Профиль | Было | Стало | Совпало |\n":
                             "\n| Model | Suite | Profile | Before | After | Matched |\n"):
                       (ru?"| Модель | Серия | Профиль | Было | Стало | Разница | Победы | Совпало |\n":
                           "| Model | Suite | Profile | Before | After | Change | Wins | Matched |\n");
        output+=checks?"| :-- | :-- | :-- | --: | --: | --: |\n":"| :-- | :-- | :-- | --: | --: | --: | --: | --: |\n";
        for (const auto& r:report.at("comparisons")) {
            auto kind=str(r.at("suite"));
            if (checks!=graded(kind)) continue;
            const auto n=std::to_string(count(r.at("n")));
            output+="| "+str(r.at("model"))+" | "+str(r.at("stage"))+" · "+kind+" | "+str(r.at("from"))+
                    " → "+str(r.at("to"))+" | ";
            for (auto k:{"control","candidate"}) {
                auto& s=r.at(k);
                if (checks) {
                    const auto& scores=s.at("passed");
                    output+=std::to_string(count(scores.at(0)));
                    if (kind=="quality") output+=" + "+std::to_string(count(scores.at(1)));
                } else output+=fixed(real(s.at("pooled")),2);
                output+=" | ";
            }
            if (!checks) {
                const auto d=real(r.at("delta_pct"));
                output+=Text(d>0?"+":"")+fixed(d,2)+"% | "+std::to_string(count(r.at("wins")))+"/"+n+" | ";
            }
            output+=std::to_string(count(r.at("matched")))+"/"+n+" |\n";
        }
    }
    return output;
}
}
