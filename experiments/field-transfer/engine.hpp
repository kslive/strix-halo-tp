// SPDX-License-Identifier: MIT
#pragma once
#include "drafts.hpp"
#include "series.hpp"
namespace st::field_transfer {
// Match the 56 paired engine observations to the client-side receipts.
// The seven extra cases run only in the first order. They do not enter
// either speed column of the mixed engine chart.
inline drafts::Study verify_engine(const Set& run,const Json& data){
    require(data.at("alias")==run.alias,"wrong model in engine data");
    auto result=drafts::verify(data);
    size_t matches=0;
    for(size_t j=0;j<2;++j){
        const auto& group=data.at("runs").at(j);
        const auto& samples=group.at("samples");
        require(samples.size()==28,"unexpected engine group size");
        size_t k=0;
        for(const auto& z:run.samples){
            if(z.group!=2||z.order!=j||k==samples.size())continue;
            const auto& item=samples.at(k++);
            require(z.seed==count(group.at("seed"))&&z.task==str(item.at("task"))&&z.prompt==count(item.at("prompt"))&&
                    z.request==str(item.at("request")),"engine input does not match the client");
            for(size_t i=0;i<2;++i){
                const auto& a=item.at(i?"patch":"base");
                const auto& b=z.replies[i];
                auto us=[&](const char* key,u64 expected){
                    return std::abs(real(a.at(key))*1.e6-double(expected))<=0.50001;
                };
                require(count(a.at("cached"))==z.cache&&count(a.at("tokens"))==b.tokens&&
                        count(a.at("reason_chars"))==b.hidden&&count(a.at("calls"))==b.tools&&
                        a.at("sha256")==b.response&&a.at("reason")==b.reason&&a.at("finish")==b.finish&&
                        a.at("ok")==b.ok&&us("seconds",b.wall)&&us("first",b.first),
                        "engine observation does not match the client");
            }
            ++matches;
        }
        require(k==samples.size(),"missing client sample");
    }
    require(matches==56&&result.at("all").n==56,"expected both orders on 28 tasks");
    return result;
}
inline drafts::List latest(drafts::List records){
    for(const auto& run:published()){
        const Text id=run.alias=="glm-pair"?"glm":"deepseek";
        const auto data=json(root()/"experiments/field-transfer/results"/(id+".json"));
        const auto current=verify_engine(run,data);
        auto dst=std::find_if(records.begin(),records.end(),[&](const auto& a){return a.id==id;});
        require(dst!=records.end()&&current.id==id&&current.model==dst->model,"missing model in chart");
        *dst=current;
    }
    return records;
}
} // namespace st::field_transfer
