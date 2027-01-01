// SPDX-License-Identifier: MIT
#include "settings.hpp"
#include "../../experiments/block-schedule/sampling.hpp"
#include <sstream>

namespace st::paired_settings {
namespace {
Words read_tasks(bool reverse){
    auto path=root()/"experiments/block-schedule"/(reverse?"sdkback.txt":"sdk.txt");
    std::istringstream input(read_file(path));
    Words list;
    for (Text t;input>>t;) list.push_back(t);
    require(list.size()==27 && list.front()=="T_warm" &&
            std::set<Text>(list.begin(),list.end()).size()==list.size(),"bad sampling task list");
    list.erase(list.begin());
    return list;
}
}
void check_response(const Json& a,const Json& b,View alias,u64 prompt,u64 limit,
                    View name,bool require_identical){
    const auto reused=count(a.at("cached"));
    require(prompt>0 && reused<=prompt && reused==count(b.at("cached")),
            "different cache use within a sampling pair");
    require(!reused || one_of(alias,{"qwen4-gufo-pair","qwen4-uncensored-pair"}),
            "unexpected cache use for this sampling profile");
    if(require_identical)drafts::verify_pair(a,b,limit,name,reused);
    else{
        drafts::verify_pair(a,a,limit,name,reused);
        drafts::verify_pair(b,b,limit,name,reused);
    }
}
drafts::Study verify(const Json& data){
    const auto alias=str(data.at("alias")),model=str(data.at("model")),family=str(data.at("family"));
    const auto& sessions=data.at("runs");
    require(data.size()==4 && sessions.is_array() && sessions.size()==2,"need two sampling runs");
    auto files=root()/"experiments/verified-drafts/results";
    Text id;
    for (auto& f:fs::directory_iterator(files)) {
        if(f.path().extension()!=".json")continue;
        auto spec=json(f.path());
        if (spec.at("alias")==alias && spec.at("family")==family && spec.at("model")==model){
            require(id.empty(),"sampling model is ambiguous");
            id=f.path().stem().string();
        }
    }
    require(!id.empty(),"unknown sampling model");
    drafts::Study result{id,model,{}};
    Suite suite;
    auto tasks=read_tasks(false);
    for (size_t j=0;j<2;++j){
        const auto& pass=sessions.at(j);
        const auto& samples=pass.at("samples");
        const auto seed=count(pass.at("seed"));
        const auto rng=count(pass.at("initial"));
        const auto order=str(pass.at("order"));
        if (j) std::reverse(tasks.begin(),tasks.end());
        require(pass.size()==4 && order==(j?"BA":"AB") && seed==(j?4729u:2933u) &&
                rng==(j?4169u:1097u) && samples.is_array() && tasks.size()==samples.size() &&
                tasks==read_tasks(j!=0),"bad sampling order or settings");
        for (size_t n=0;n<tasks.size();++n) {
            const auto& name=tasks[n];
            const auto& sample=samples[n];
            require(name.size()>2 && name[1]=='_' && sample.size()==6 && sample.at("task")==name,
                    "bad sampling name or observation");
            const auto mode=name.substr(0,1);
            auto fixture=fixed_task(suite,alias,family,name.substr(2),static_cast<unsigned>(seed));
            sample_mode(fixture.spec,name[0],static_cast<unsigned>(seed),false);
            const auto& body=fixture.spec.at("body");
            require(!body.contains("temperature") && count(sample.at("prompt"))>0 &&
                    sample.at("group")==fixture.group && sample.at("request")==sha256(body.dump()),
                    "changed sampling request " + name);
            const auto& a=sample.at("base");
            const auto& b=sample.at("patch");
            check_response(a,b,alias,count(sample.at("prompt")),count(body.at("max_tokens")),name,true);
            for (const auto& k : {Text("all"),order,mode}) {
                result.parts[k].append(a,b);
                auto& limited=result.parts["limit-"+k];
                if (a.at("finish")=="length") limited.append(a,b);
            }
        }
    }
    require(result.at("D").n==32 && result.at("T").n==4 && result.at("R").n==4 &&
            result.at("L").n==6 && result.at("H").n==6,"unexpected sampling coverage");
    return result;
}

Text summary(const drafts::List& records,bool ru) {
    auto number = [ru](double x) {
        auto s=fixed(x,2);
        if (ru) std::replace(s.begin(),s.end(),'.',',');
        return s;
    };
    std::ostringstream s;
    s << (ru ? "| Модель | Режим | Совпало | Прошли | По лимиту | Токенов | Генерация, ток/с | Время, с |\n"
             : "| Model | Mode | Identical | Passed | Hit cap | Tokens | Decode, tok/s | Elapsed, s |\n")
      << "| :-- | :-- | --: | --: | --: | --: | --: | --: |\n";
    for (auto& row:records) {
        for (auto label:{"D","L","H","T","R","all"}) {
            const auto& p=row.at(label);
            s << "| [" << row.model << "](sampling/"<<row.id<<".json) | " << label
              << " | " << p.n << "/" << p.n << " | " << p.ok << "/" << p.n
              << " | " << row.at("limit-"+Text(label)).n << " | " << p.base.tokens << " | " << number(p.base.rate()) << " → " << number(p.patch.rate())
              << " | " << number(p.base.seconds) << " → " << number(p.patch.seconds) << " |\n";
        }
    }
    return s.str();
}
} // namespace st::paired_settings
