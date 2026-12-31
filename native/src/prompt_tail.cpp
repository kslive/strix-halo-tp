// SPDX-License-Identifier: MIT
#include "prompt_partition.hpp"
#include "../../experiments/verified-drafts/requests.hpp"
#include <sstream>
namespace st::partition {
Text tail_table(const Json& longer,const Json& data,bool ru) {
    auto number=[&](double v){Text t=fixed(v,2);if(ru)std::replace(t.begin(),t.end(),'.',',');return t;};
    auto accepted=drafts::verify_depth(longer);
    require(accepted.id=="glm" && data.size()==4 && data.at("model")==longer.at("model") &&
            data.at("alias")=="glm-pair" && data.at("family")=="glm","not a GLM tail check");
    const auto& groups=data.at("runs");
    const auto& first=longer.at("runs").at(0);
    require(groups.is_array() && groups.size()==2,"missing order");
    std::ostringstream s;
    s << (ru ? "| Запрос | Порядок | Вход, токены | Проверка | Ввод, с | До первого события, с | Полный ответ, с |\n"
             : "| Request | Order | Input tokens | Test | Prefill, s | To first event, s | End to end, s |\n")
      << "|---|---|---:|---|---:|---:|---:|\n";
    Suite suite;
    std::map<Text,Json> control;
    for(const auto& row:first.at("samples"))control.emplace(str(row.at("task")),row);
    for(size_t j=0;j<2;++j){
        const auto& session=groups[j];
        const auto& rows=session.at("samples");
        const auto order=str(session.at("order"));
        const auto seed=count(session.at("seed"));
        const auto tasks=j?Words{"deep","archive","warehouse"}:Words{"archive","deep"};
        require(session.size()==3 && order==(j?"BA":"AB") && seed==count(first.at("seed")) &&
                rows.is_array() && rows.size()==tasks.size(),"invalid long dataset");
        for(size_t k=0;k<tasks.size();++k) {
            const auto& t=tasks[k];
            const auto& row=rows[k];
            auto fixture=fixed_task(suite,"glm-pair","glm",t,static_cast<unsigned>(seed));
            auto& body=fixture.spec.at("body");
            const auto length=count(row.at("prompt"));
            const auto& a=row.at("base");const auto& b=row.at("patch");
            require(row.size()==6 && row.at("task")==t && row.at("group")==fixture.group &&
                row.at("request")==sha256(body.dump()) && length>=(t=="warehouse"?100000u:20000u) &&
                length<1048576u,"unexpected long prompt");
            drafts::verify_pair(a,b,count(body.at("max_tokens")),t);
            if(!j)require(control.at(t)==row,"the first pass must cite the original observations");
            if(j && t!="warehouse"){
                const auto& ref=control.at(t);
                require(length==count(ref.at("prompt")) && row.at("request")==ref.at("request"),
                        "the repeated request is different");
                drafts::verify_pair(ref.at("base"),a,count(body.at("max_tokens")),t);
            }
            auto times=[&](const Text& field,double scale) {
                return number(real(a.at(field))/scale)+" → "+number(real(b.at(field))/scale);
            };
            const auto ok=a.at("ok").get<bool>();
            s<<"| "<<t<<" | "<<order<<" | "<<length<<" | "
             <<(ok?(ru?"Да":"Pass"):(ru?"Нет":"Fail"))<<" | "<<times("prefill_ms",1000)
             <<" | "<<times("first",1)<<" | "<<times("seconds",1)<<" |\n";
        }
    }
    return s.str();
}
} // namespace st::partition
