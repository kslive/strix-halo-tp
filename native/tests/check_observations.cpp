// SPDX-License-Identifier: MIT
#include "../../experiments/edit-cursor/comparison.hpp"
#include "../../experiments/edit-cursor/independent.hpp"
#include "../../experiments/repeated-edits/results.hpp"

using namespace st;
namespace {
void exercise(const repeated_edits::StudyProfile& profile,const Json& data,const Json& timing){
    using namespace repeated_edits;
    const auto run=read_paired_study(data,profile);
    check_gate(totals(run));
    require(run.samples.size()==85&&run.alias==profile.alias&&run.title==profile.title,"bad identity");
    auto aggregate=field_transfer::verify_engine(run,timing);
    require(aggregate.id==profile.id&&aggregate.model==profile.title&&aggregate.at("all").n==56,
            "wrong profile in engine measurements");
    auto altered=profile;
    altered.alias="missing-pair";
    rejects([&]{(void)read_paired_study(data,altered);});
    altered=profile;
    std::swap(altered.forward,altered.reverse);
    rejects([&]{(void)read_paired_study(data,altered);});
    for(size_t j=0;j<4;++j){
        auto bad=data;
        auto& pair=bad.at("pairs").at(j);
        auto& entries=pair.at("samples");
        pair.at("order")=j%2?"AB":"BA";
        rejects([&]{(void)read_paired_study(bad,profile);});
        pair.at("order")=j%2?"BA":"AB";
        auto& z=entries.at(0);
        const auto saved=z;
        z.at("trial").at("response")=Text(64,'x');
        rejects([&]{(void)read_paired_study(bad,profile);});
        z=saved;
        z.at("trial").at("tools")=count(z.at("base").at("tools"))+1;
        rejects([&]{(void)read_paired_study(bad,profile);});
        z=saved;
        z.at("trial").at("ok")=!z.at("base").at("ok").get<bool>();
        rejects([&]{(void)read_paired_study(bad,profile);});
        z=saved;
        z.at("trial").at("first")=count(z.at("trial").at("wall"))+1;
        rejects([&]{(void)read_paired_study(bad,profile);});
        z=saved;
        entries.erase(entries.begin());
        rejects([&]{(void)read_paired_study(bad,profile);});
    }
    for(size_t j=0;j<2;++j){
        auto mismatch=timing;
        auto& point=mismatch.at("runs").at(j).at("samples").at(2);
        auto original=point;
        point.at("patch").at("first")=real(point.at("patch").at("first"))+0.001;
        rejects([&]{(void)field_transfer::verify_engine(run,mismatch);});
        point=original;
        auto hash=str(point.at("request"));
        hash.at(0)=hash.at(0)=='f'?'0':'f';
        point.at("request")=hash;
        rejects([&]{(void)field_transfer::verify_engine(run,mismatch);});
    }
    for(bool ru:{false,true}){
        require(!details(run,ru).empty()&&!describe(run,ru).empty(),"empty paired report");
        for(bool phone:{false,true})require(!chart(run,ru,phone).empty(),"empty latency chart");
    }
    std::cout<<profile.id<<": 85 client pairs, 56 engine pairs and 30 rejection checks\n";
}
}
int main(){return command([]{
    const auto folder=root()/"experiments/repeated-edits";
    exercise(repeated_edits::original_profile,json(folder/"deepseek.json"),json(folder/"results/deepseek.json"));
    for(const auto& p:edit_cursor::series){
        const auto data=json(edit_cursor::directory()/"independent"/edit_cursor::name(p));
        const auto held=edit_cursor::independent(p,data);
        const size_t rounds=(Text(p.alias)=="qwen-fast-pair")?6:4;
        require(held.samples.size()==6*rounds,"missing additional edits");
        for(size_t j=0;j<rounds;++j){
            auto bad=data;
            auto& batch=bad.at("pairs").at(j);
            const auto saved=batch;
            auto reject=[&]{rejects([&]{(void)edit_cursor::independent(p,bad);});batch=saved;};
            batch.at("seed")=0;reject();
            batch.at("order")=j%2?"AB":"BA";reject();
            batch.at("samples").at(0).at("cached")=1;reject();
            batch.at("samples").at(0).at("trial").at("response")=Text(64,'x');reject();
            batch.at("samples").at(1).at("request")=batch.at("samples").at(0).at("request");reject();
            batch.at("samples").erase(batch.at("samples").begin());reject();
        }
        exercise(p,json(edit_cursor::directory()/edit_cursor::name(p)),
                 json(edit_cursor::directory()/"results"/edit_cursor::name(p)));
    }
    require(edit_cursor::latest(drafts::published()).size()==8,"wrong number of profiles");
    const auto studies=edit_cursor::comparisons();
    for(const auto& item:studies){
        const auto score=edit_cursor::influence(item);
        require(score.both<=score.wins&&score.wins<=6&&score.smallest<=score.largest&&
                score.first_ms[0]>0&&score.first_ms[1]>0,"invalid edit range");
        auto broken=item;
        require(broken.samples.front().task.starts_with("sync_"),"missing first edit");
        broken.samples.front().order=1;
        rejects([&]{(void)edit_cursor::influence(broken);});
        broken=item;
        broken.samples.erase(broken.samples.begin());
        rejects([&]{(void)edit_cursor::influence(broken);});
        broken=item;
        broken.samples.front().replies[1].ok=!broken.samples.front().replies[0].ok;
        rejects([&]{(void)edit_cursor::influence(broken);});
    }
    for(bool ru:{false,true}){
        const auto table=edit_cursor::summary(studies,ru);
        for(bool phone:{false,true}){
            const auto svg=edit_cursor::comparison(studies,ru,phone);
            for(const auto& run:studies){
                const auto g=repeated_edits::totals(run);
                for(const auto& item:{run.title,field_transfer::interval(g.edits.all,ru),
                                      field_transfer::change(g.edits.all.saving(),ru),
                                      field_transfer::change(g.general.all.saving(),ru),
                                      std::to_string(g.combined.all.ok)+"/85"}){
                    require(table.find(item)!=table.npos && svg.find(item)!=svg.npos,"missing paired measurement");
                }
            }
        }
    }
});}
