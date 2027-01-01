// SPDX-License-Identifier: MIT
#include "scoreboard.hpp"
#include "../../experiments/engine-pairs/results.hpp"

using namespace st;
using namespace st::pages;
namespace {
size_t occurrences(View body,View needle){
    size_t i=0,n=0;
    while((i=body.find(needle,i))!=View::npos){++n;i+=needle.size();}
    return n;
}
struct RawRow {
    Text name,id,alias,study;
    std::optional<double> single;
    double pair=0,before=0,after=0,seconds[2]={};
    size_t ok=0;
};
// Recompute independently of the page and chart renderers. The API rate
// omits the first token. Engine throughput uses the engine's own timer.
RawRow recompute(const Entry& model,const drafts::List& data,std::map<Text,drafts::Pair>& tasks){
    const auto it=std::find_if(data.begin(),data.end(),[&](const auto& test){return test.model==model.name;});
    require(it!=data.end(),"missing paired inputs");
    const auto engine=json(root()/"experiments/engine-pairs/results"/(it->id+".json"));
    RawRow row{Text(model.name),Text(model.id),str(engine.at("alias")),it->id,model.single};
    const auto snapshot=json(root()/"experiments/verified-drafts/api"/(row.id+".json"));
    std::vector<double> rates;
    for(const auto& v:snapshot.at("sets").at("speed").at("rows")){
        require(count(v.at(2))==320,"speed request length changed");
        rates.push_back(319./(real(v.at(4))-real(v.at(3))));
    }
    // Muse runs the reverse pass only. All other profiles use both orders.
    require(rates.size()==(row.id=="muse-glimmer-15-30b"?10U:20U),"incomplete API retest");
    std::sort(rates.begin(),rates.end());
    const auto mid=rates.size()/2;
    row.pair=(rates.at(mid-1)+rates.at(mid))/2;
    double millis[2]={},tokens=0;
    size_t n=0;
    for(const auto& run:engine.at("runs")){
        for(const auto& sample:run.at("samples")){
            const auto& a=sample.at("base");
            const auto& b=sample.at("patch");
            for(auto key:{"ok","tokens","sha256","finish","reason","calls"})
                require(a.at(key)==b.at(key),"mismatched output in direct comparison");
            // The short quality suite includes one task that calls a tool.
            const auto group=str(sample.at("group"));
            const Text key=group=="tools" || sample.at("task")=="tool"?"tools":group=="quality"?"checks":
                           group=="long"?"long":group=="free"?"open":"data";
            tasks[key].append(a,b);
            ++n;
            row.ok+=a.at("ok").get<bool>();
            tokens+=count(a.at("tokens"));
            for(int j:{0,1}){
                const auto& value=j?b:a;
                row.seconds[j]+=real(value.at("seconds"));
                millis[j]+=real(value.at("decode_ms"));
            }
        }
    }
    require(n==56 && millis[0]>0 && millis[1]>0,"missing engine observations");
    row.before=1000*tokens/millis[0];
    row.after=1000*tokens/millis[1];
    return row;
}
void rows_match(View svg,const std::vector<RawRow>& rows,bool software,bool ru){
    size_t offset=0;
    for(size_t i=0;i<rows.size();++i){
        const auto& r=rows[i];
        const auto label=">"+r.name+"</text>";
        const auto start=svg.find(label,offset);
        const auto end=i+1==rows.size()?svg.size():svg.find(">"+rows[i+1].name+"</text>",start);
        require(start<end && end<=svg.size() && occurrences(svg,label)==1,"missing or misordered model");
        const auto row=svg.substr(start,end-start);
        auto has=[&](Text s){return row.find(">"+s+"</text>")!=View::npos;};
        const auto a=software?std::optional<double>(r.before):r.single;
        const double b=software?r.after:r.pair;
        require(has(fmt(b,ru)),"wrong final throughput");
        if(a){
            const auto gain=100*(b/ *a-1);
            require(has(fmt(*a,ru)) && has((gain>=0?"+":"")+fmt(gain,ru)+"%"),"invalid baseline or gain");
        }else require(r.id==deep && occurrences(row,">—</text>")==2 &&
                     row.find("fill=\"url(#warm)\"")==View::npos,"missing reference must not look measured");
        offset=end;
    }
    require(occurrences(svg,"fill=\"url(#cool)\"")==8 &&
            occurrences(svg,"fill=\"url(#warm)\"")==size_t(software?8:7),"wrong number of bars");
}
} // namespace

int main(){return command([]{
    const auto active=serving(models(),json(root()/"experiments/read-ahead/runs.json"),api_snapshots());
    drafts::List studies;
    for(const auto& entry:fs::directory_iterator(root()/"experiments/engine-pairs/results")){
        const auto& p=entry.path();
        if(p.extension()==".json")studies.push_back(engine_pairs::read(json(p),p.stem().string()));
    }
    const Scoreboard board(active,studies);
    require(board.rows.size()==8 && board.singles==7,"wrong number of current profiles");
    std::vector<RawRow> observations;
    std::map<Text,drafts::Pair> tasks;
    double before=0,after=0;
    size_t correct=0;
    for(const auto& m:active){
        auto r=recompute(m,studies,tasks);
        before+=r.seconds[0];
        after+=r.seconds[1];
        correct+=r.ok;
        observations.push_back(r);
    }
    require(board.total.n==448 && board.total.ok==correct &&
            std::abs(board.total.base.seconds-before)<1.e-6 &&
            std::abs(board.total.patch.seconds-after)<1.e-6,"summary must include every reply");
    for(bool ru:{false,true}){
        const Text suffix=ru?"-ru":"";
        auto doc=read_file(root()/(ru?"README.ru.md":"README.md"));
        auto patches=read_file(root()/(ru?"PATCHES.ru.md":"PATCHES.md"));
        auto index=board.patches(ru);
        require(tasks.size()==5 && board.tasks.size()==tasks.size() &&
                patches.find(trim(board.by_task(ru)))!=Text::npos &&
                doc.find(board.contrast(ru))!=Text::npos,"missing request breakdown");
        for(const auto& [key,expected]:tasks){
            const auto& actual=board.tasks.at(key);
            require(expected.n==actual.n && expected.ok==actual.ok &&
                    std::abs(expected.base.seconds-actual.base.seconds)<1.e-6 &&
                    std::abs(expected.patch.seconds-actual.patch.seconds)<1.e-6,
                    "wrong totals for "+key);
            auto delta=fmt(-expected.saved(),ru)+"%";
            require(board.by_task(ru).find(delta)!=Text::npos,"wrong duration change");
            if(one_of(key,{"tools","data","open"}))
                require(board.contrast(ru).find(delta)!=Text::npos,"wrong duration on home page");
        }
        require(patches.find(trim(index))!=Text::npos && occurrences(index,"<details>")==8,
                "missing list of measured changes");
        for(const auto& r:observations){
            const Text ref="experiments/engine-pairs/results/"+r.study+".json";
            require(index.find("["+r.name+"](models/"+r.id+"/)")!=Text::npos &&
                    index.find("["+fmt(r.seconds[0],ru)+" → "+fmt(r.seconds[1],ru)+"]("+ref+")")!=Text::npos &&
                    index.find(r.alias)!=Text::npos,"wrong times or sources for profile");
        }
        require(occurrences(doc,"<picture>")==2 && occurrences(doc,"<source media=")==2 &&
                doc.find("GLM-5.4")==Text::npos && doc.find("assets/strix-halo")!=Text::npos,
                "home should have the cover and two current comparisons");
        const auto summary=board.takeaway(true,ru);
        require(summary.find("448")!=Text::npos && summary.find(std::to_string(correct))!=Text::npos &&
                summary.find(fmt(100*(after/before-1),ru)+"%")!=Text::npos,"wrong elapsed time delta");
        for(bool software:{false,true}){
            require(doc.find(board.takeaway(software,ru))!=Text::npos,"outdated summary");
            for(bool phone:{false,true}){
                const Text key=software?"patch-speed":"station-speed";
                const auto stem=key+(phone?"-small":"")+suffix;
                const auto path=current_asset(doc,stem);
                auto svg=read_file(root()/path);
                require(svg==board.chart(software,ru,phone) && path==fingerprint(stem,svg) &&
                        doc.find((phone?"srcset=\"":"src=\"")+path+"\"")!=Text::npos,
                        "missing or stale graphic");
                rows_match(svg,observations,software,ru);
            }
        }
    }
    // A changed single-host run must not change the engine comparison.
    auto copy=active;
    copy.front().single=61.25;
    Scoreboard updated(copy,studies);
    for(bool software:{false,true})
        require((updated.chart(software,false,false)==board.chart(software,false,false))==software,
                "API and engine comparators got mixed");
    copy.front().single=0;
    rejects([&]{Scoreboard invalid(copy,studies);});
    auto bad=studies;
    bad.front().parts.at("all").patch.tokens++;
    rejects([&]{Scoreboard invalid(active,bad);});
    bad=studies;bad.front().parts.at("all").n--;
    rejects([&]{Scoreboard invalid(active,bad);});
    bad=studies;bad.front().parts.at("tools").base.seconds+=1;
    rejects([&]{Scoreboard invalid(active,bad);});
    bad=studies;bad.front().model=bad.back().model;
    rejects([&]{Scoreboard invalid(active,bad);});
    rejects([&]{Scoreboard invalid(add_glm54(active),studies);});
});}
