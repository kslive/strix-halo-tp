// SPDX-License-Identifier: MIT
// Tables in the study and its overview share the checked comparison data.
#include "pages.hpp"
#include <map>
#include <set>

namespace st::pages {
Text draft_counts(const List& list,const Json& data,const Json& captures){
    const Words names={"qwen4-35b-a3b","qwen4-35b-a3b-uncensored",
                       "qwen38-flash-next-q2","qwen38-flash-next-q4"};
    const Words choices={"width-default","width-fixed","width-session","width-ratio"};
    const auto& records=data.at("records");
    const auto& sources=data.at("sources");
    require(data.size()==3&&sources.is_object()&&sources.size()==names.size()&&
            data.at("fields")==Json::array({"rounds","proposed","accepted"})&&
            records.is_object()&&records.size()==names.size(),"draft count format");
    std::ostringstream s;
    s<<"| Model | Width | Rounds with drafts | Proposed | Accepted | Acceptance | Decode time, s |\n"
      "| :-- | :-- | --: | --: | --: | --: | --: |\n";
    for(const auto& model:names){
        const auto& group=records.at(model);
        auto m=std::find_if(list.begin(),list.end(),[&](const Entry& e){return e.id==model;});
        require(m!=list.end()&&group.is_object()&&group.size()==choices.size(),"draft count family");
        for(const auto& key:choices){
            const auto& rows=group.at(key);
            require(rows.is_array()&&rows.size()==10,"draft count samples");
            const auto& mapping=sources.at(model);
            require(mapping.is_object()&&mapping.size()==choices.size(),"draft capture map");
            const auto source=str(mapping.at(key));
            const auto& run=captures.at(source);
            require(str(run.at("model"))==model&&str(run.at("profile"))==key&&
                    str(run.at("suite"))=="short-forward"&&run.at("rows").size()==rows.size(),
                    "wrong draft timing capture");
            double seconds=0;
            for(const auto& sample:run.at("rows")){
                require(count(sample.at(2))==320,"draft token budget");
                seconds+=real(sample.at(4))-real(sample.at(3));
            }
            require(seconds>0,"draft timing evidence");
            u64 rounds=0,proposed=0,accepted=0;
            for(const auto& row:rows){
                require(row.is_array()&&row.size()==3,"draft counters");
                const auto r=count(row.at(0)),p=count(row.at(1)),a=count(row.at(2));
                require(r>0&&r<=320&&r<=p&&p<=7*r&&a<=p&&r+a<=320,"inconsistent draft counters");
                rounds+=r;proposed+=p;accepted+=a;
            }
            s<<"| "<<m->name<<" | `"<<key.substr(6)<<"` | "<<rounds<<" | "<<proposed
             <<" | "<<accepted<<" | "<<fmt(100.0*double(accepted)/double(proposed))<<"% | "
             <<fixed(seconds,3)<<" |\n";
        }
    }
    return s.str();
}
Text run_totals(const Json& data,const Json& choices,bool ru){
    const auto& runs=data.at("runs");
    std::ostringstream s;
    s<<tr(ru,"| Profile | Before, tok/s | After, tok/s | Change | Time, s | Saved, s |",
             "| Профиль | Было, ток/с | Стало, ток/с | Прирост | Время, с | Экономия, с |")
     <<"\n| :-- | --: | --: | --: | --: | --: |\n";
    for(auto it=choices.begin();it!=choices.end();++it){
        const auto model=it.key();const auto profile=str(it.value());
        std::map<Text,Text> matched;
        for(const auto& comparison:data.at("comparisons")){
            if(!one_of(str(comparison.at("stage")),{"repeat","verify"}))continue;
            const auto& before=comparison.at("before");const auto& after=comparison.at("after");
            require(before.size()==after.size(),"unbalanced comparison");
            for(size_t j=0;j<before.size();++j){
                const auto a=str(before.at(j)),b=str(after.at(j));
                const auto& c=runs.at(a);const auto& d=runs.at(b);
                if(str(c.at("model"))!=model||str(c.at("profile"))!="base"||
                   str(d.at("profile"))!=profile||
                   !one_of(str(c.at("suite")),{"speed","long-forward","long-reverse","cross-forward","cross-reverse"}))
                    continue;
                require(str(d.at("model"))==model&&d.at("suite")==c.at("suite"),"unequal suites");
                require(matched.emplace(a,b).first->second==b,"inconsistent run pairing");
            }
        }
        // The two holdout comparisons share one reverse pass. Count it once.
        std::set<Text> seen;
        size_t rows=0;u64 tokens=0;double old_time=0,new_time=0,old_decode=0,new_decode=0;
        for(const auto& [a,b]:matched){
            require(seen.insert(b).second,"duplicate candidate");
            const auto& x=runs.at(a).at("rows");const auto& y=runs.at(b).at("rows");
            require(x.size()==y.size(),"unequal run sizes");
            for(size_t j=0;j<x.size();++j){
                const auto& c=x.at(j);const auto& d=y.at(j);
                for(auto k:{0,1,2,5,6})require(c.at(k)==d.at(k),"unmatched totals");
                require(count(c.at(2))>1,"short answer in totals");
                ++rows;tokens+=count(c.at(2))-1;
                old_time+=real(c.at(4));new_time+=real(d.at(4));
                old_decode+=real(c.at(4))-real(c.at(3));new_decode+=real(d.at(4))-real(d.at(3));
            }
        }
        require(matched.size()==8&&rows==116&&new_decode>0&&old_decode>0,"incomplete Qwen4 comparison");
        const auto change=100*(old_decode/new_decode-1);
        s<<"| "<<(model==q4?"A3B":"Uncensored")<<" · `"<<profile<<"` | "
         <<fmt(double(tokens)/old_decode,ru)<<" | "<<fmt(double(tokens)/new_decode,ru)
         <<" | "<<(change>=0?"+":"")<<fmt(change,ru)<<"% | "<<fmt(old_time,ru)<<" → "
         <<fmt(new_time,ru)<<" | "<<fmt(old_time-new_time,ru)<<" |\n";
    }
    return s.str();
}
namespace {
Text rate_change(const Json& row,View key,bool ru){
    const auto a=real(row.at("control").at(Text(key)));
    const auto b=real(row.at("candidate").at(Text(key)));
    require(a>0 && b>0,"invalid decode rate");
    // Use the time-based delta calculated before rounding the two rates.
    const auto d=key=="pooled"?real(row.at("delta_pct")):100.0*(b/a-1.0);
    const auto p=fmt(d,ru);
    const Text sign=d>0 && p!=fmt(0,ru)?"+":"";
    return fmt(a,ru)+" → "+fmt(b,ru)+" ("+sign+p+"%)";
}
} // namespace
Text reloads(const List& list,const Json& data,const Json& report,bool ru){
    const auto& ids=data.at("comparisons");
    const auto& rows=report.at("comparisons");
    require(ids.size()==rows.size(),"incomplete reload data");
    std::ostringstream s;
    s<<tr(ru,"| Model | Profile | Median, tok/s | Pooled, tok/s | Faster | Matched |",
             "| Модель | Профиль | Медиана, ток/с | По общему времени, ток/с | Быстрее | Совпало |")
     <<"\n| :-- | :-- | --: | --: | --: | --: |\n";
    std::set<std::pair<Text,Text>> seen;
    size_t pairs=0;
    for(size_t i=0;i<ids.size();++i){
        const auto& entry=ids.at(i);
        if(str(entry.at("stage"))!="reload")continue;
        const auto& row=rows.at(i);
        const auto model=str(row.at("model")),profile=str(row.at("to"));
        const auto found=std::find_if(list.begin(),list.end(),[&](const auto& m){return m.id==model;});
        const auto& old=entry.at("before");const auto& next=entry.at("after");
        const auto n=count(row.at("n"));
        require(found!=list.end() && str(row.at("stage"))=="reload" && str(row.at("suite"))=="short" &&
                str(row.at("from"))=="base" && profile!="base" && old.size()==next.size() &&
                (old.size()==1 || old.size()==2) && n==old.size()*(model==muse?10U:20U),
                "unexpected reload comparison");
        if(old.size()==1){++pairs;continue;}
        require(seen.emplace(model,profile).second,"duplicate reload comparison");
        std::set<Text> sessions;
        for(size_t j=0;j<2;++j){
            require(sessions.insert(str(old.at(j))).second && sessions.insert(str(next.at(j))).second,
                    "reused session in reload comparison");
            Json part={{"stage","reload"},{"before",Json::array({old.at(j)})},{"after",Json::array({next.at(j)})}};
            require(std::count(ids.begin(),ids.end(),part)==1,"missing paired session");
        }
        s<<"| "<<found->name<<" | `"<<profile<<"` | "<<rate_change(row,"median",ru)
         <<" | "<<rate_change(row,"pooled",ru)<<" | "<<count(row.at("wins"))<<"/"<<n
         <<" | "<<count(row.at("matched"))<<"/"<<n<<" |\n";
    }
    require(pairs==2*seen.size(),"missing aggregate reload comparison");
    return s.str();
}
Text warm_prompts(const Json& runs,const Json& report,bool ru){
    const auto& ids=runs.at("comparisons");
    const auto& values=report.at("comparisons");
    require(ids.size()==values.size(),"comparison count");
    std::ostringstream s;
    s<<tr(ru,"| Model | After | Full hits | Median, tok/s | Pooled, tok/s | Matched |",
             "| Модель | После серии | Весь запрос в кеше | Медиана, ток/с | По общему времени, ток/с | Совпало |")
     <<"\n| :-- | :-- | --: | --: | --: | --: |\n";
    for(bool is_uncensored:{false,true}){
        const Text name=is_uncensored?"Uncensored":"A3B";
        const Text tag=is_uncensored?"uncensored":"a3b";
        const Text choice=is_uncensored?"size3":"line8";
        const Words conditions={Text(tr(ru,"Long","Длинные ответы")),
                                Text(tr(ru,"12 prompts, reverse","12 задач, обратный порядок")),
                                Text(tr(ru,"12 prompts, forward","12 задач, прямой порядок"))};
        for(size_t order=0;order<conditions.size();++order){
            const auto part="-speed-"+std::to_string(order+1);
            size_t found=0;
            for(size_t i=0;i<ids.size();++i){
                const auto& key=ids.at(i);
                if(key.at("before")!=Json::array({tag+"-base"+part}) ||
                   key.at("after")!=Json::array({tag+"-"+choice+part}))continue;
                const auto& row=values.at(i);
                const auto& a=row.at("control");const auto& b=row.at("candidate");
                const auto n=count(row.at("n"));
                require(str(row.at("stage"))=="verify"&&str(row.at("suite"))=="short"&&n==20&&
                        str(row.at("to"))==choice&&str(row.at("from"))=="base"&&
                        a.at("cache")==b.at("cache")&&count(a.at("cache").at("reported"))==n,
                        "cache comparison mismatch");
                s<<"| "<<name<<" | "<<conditions.at(order)<<" | "<<count(a.at("cache").at("full"))<<"/20 | "
                 <<rate_change(row,"median",ru)<<" | "<<rate_change(row,"pooled",ru)<<" | "
                 <<count(row.at("matched"))<<"/20 |\n";
                ++found;
            }
            require(found==1,"missing repeated request series");
        }
    }
    return s.str();
}
Text qwen_controls(const List& list,const Json& report,View model,bool ru){
    require(model==uncensored||model==q4,"unknown Qwen4 comparison");
    const bool adaptive=model==uncensored;
    const Text profile=adaptive?"size3":"line8";
    const Json pick={{Text(model),profile}};
    std::ostringstream s;
    s<<tr(ru,"| Control | Before, tok/s | With ","| Исходный вариант | Было, ток/с | С ")
     <<'`'<<profile<<'`'<<tr(ru,", tok/s | Gain | Wins |",", ток/с | Прирост | Победы |")
     <<"\n| :-- | --: | --: | --: | --: |\n";
    std::optional<double> target;
    auto line=[&](View control,View en,View local){
        const auto row=trials(list,report,pick,"short","repeat",control).at(0);
        require((!target||*target==row.b)&&row.matched==row.total,"incompatible Qwen4 controls");
        target=row.b;
        s<<"| `"<<control<<"` · "<<tr(ru,en,local)<<" | "<<fmt(row.a,ru)<<" | "<<fmt(row.b,ru)
         <<" | "<<(row.d>=0?"+":"")<<fmt(row.d,ru)<<"% | "<<row.wins<<"/"<<row.total<<" |\n";
    };
    line("base","original preset","исходный профиль");
    if(adaptive){
        line("built","new build, original settings","новая сборка, исходные настройки");
        line("line8","same build, fixed 8 MiB","та же сборка, постоянные 8 МиБ");
    }else{
        line("read8","original build, 8 MiB","исходная сборка, 8 МиБ");
        line("built8","same build, 8 MiB, original stride","та же новая сборка, 8 МиБ, исходный шаг");
    }
    return s.str();
}
Text model_trials(const Json& report,View model,View profile){
    const Json* short_run=nullptr;
    const Json* fresh=nullptr;
    const Json* long_run=nullptr;
    const Json* mixed=nullptr;
    const Json* smoke=nullptr;
    const Json* quality_run=nullptr;
    for(const auto& row:report.at("comparisons")){
        if(str(row.at("model"))!=model||str(row.at("from"))!="base"||str(row.at("to"))!=profile)continue;
        const auto stage=str(row.at("stage")),suite=str(row.at("suite"));
        const auto n=count(row.at("n"));
        auto take=[&](const Json*& slot,u64 size){
            require(!slot&&n==size,"ambiguous profile test");
            slot=&row;
        };
        if(stage=="repeat"&&suite=="short")take(short_run,20);
        if(stage=="verify"&&suite=="long")take(long_run,20);
        if(suite=="holdout"&&n==24){
            if(stage=="verify")take(fresh,24);
            if(stage=="repeat")take(mixed,24);
        }
        if(stage=="verify"&&suite=="smoke")take(smoke,4);
        if(stage=="verify"&&suite=="quality")take(quality_run,48);
    }
    require(short_run,"no paired short run for this profile");
    std::ostringstream s;
    s<<"We compared `"<<profile<<"` with `base` using both hosts for one response. "
     <<"We ran each set once in each order. Throughput pools tokens and time after the first token. "
     <<"First-token times are medians.\n\n"
     <<"| Test | Pooled tok/s before → after | First token, ms | Change | Faster prompts | Matched responses |\n"
     <<"| :-- | --: | --: | --: | --: | --: |\n";
    auto line=[&](View name,const Json* row){
        if(!row)return;
        const auto& a=row->at("control");
        const auto& b=row->at("candidate");
        const auto rates=fmt(real(a.at("pooled")))+" → "+fmt(real(b.at("pooled")));
        const auto first=fixed(real(a.at("first_ms")),1)+" → "+fixed(real(b.at("first_ms")),1);
        const auto delta=real(row->at("delta_pct"));
        const auto n=count(row->at("n")),prompts=count(row->at("prompts"));
        require(n==2*prompts&&count(row->at("prompts_won"))<=prompts,"unexpected prompt count");
        s<<"| "<<name<<" | "<<rates<<" | "<<first
         <<" | "<<(delta>=0?"+":"")<<fmt(delta)<<"% | "<<count(row->at("prompts_won"))<<"/"<<prompts
         <<" | "<<count(row->at("matched"))<<"/"<<n<<" |\n";
    };
    line("Tuning · 320 tokens",short_run);
    line("Long · up to 2,048",long_run);
    line("Other prompts · fresh",fresh);
    line("Other prompts · mixed",mixed);
    s<<"\nWe count a prompt as faster if its two responses together improved. "
     <<"A match requires the same output digest, token count and stop reason.";
    if(fresh)s<<" The other prompts were held out during tuning and used a 1,024-token limit.";
    if(mixed)s<<" Both fresh runs started after a reload and warm-up. In the mixed test, the forward pass followed a longer workload.";
    s<<"\n";
    if(smoke&&quality_run){
        const auto same=count(smoke->at("same_verdict"))+count(quality_run->at("same_verdict"));
        const auto matched=count(smoke->at("matched"))+count(quality_run->at("matched"));
        const auto& passed=quality_run->at("candidate").at("passed");
        s<<"\n**Answer checks** · "<<count(smoke->at("candidate").at("passed").at(0))<<"/4 basic checks, "
         <<count(passed.at(0))<<"/24 with reasoning off and "<<count(passed.at(1))<<"/24 with reasoning on. "
         <<"Across all 52 checks, "<<same<<" verdicts and "<<matched<<" outputs matched the control.\n";
    }
    return s.str();
}
Text recipe(View model,View profile,const Json& spec){
    require(identifier(model)&&identifier(profile),"unexpected profile name in recipe");
    const auto patch=str(spec.at("patch"));
    require(one_of(patch,{"stock","gufo","payload","price","dense","sliced","laguna-q6","laguna"}),"unknown patch");
    const auto preset=json(root()/"models"/model/"preset.json");
    Text engine=str(preset.at("engine"));
    if(engine=="muse")engine="gufo";
    const bool laguna=engine=="laguna";
    require(one_of(engine,{"gufo","gufo-rx4","laguna"}),"unsupported recipe engine");
    Words layers;
    if(patch!="stock"){
        require(laguna==one_of(patch,{"laguna-q6","laguna"}),"patch and engine disagree");
        if(!laguna)engine="gufo-rx4";
        if(patch=="price"||patch=="payload"){
            layers={"gufo","payload"};
            if(patch=="price")layers.push_back("price");
        }else layers.push_back(patch);
    }
    const auto dir="read-"+Text(model)+"-"+Text(profile);
    std::ostringstream s;
    s<<"\n<details>\n<summary>Reproduce the read-ahead test on both hosts</summary>\n\n"
     <<"For the standard accelerated build, use [the full patch set](#accelerated-build). "
     <<"These commands reproduce only the earlier read-ahead comparison.\n\n"
     <<"Start in the repository root with the [native tools](../../docs/BUILD.md) and "
     <<"[verified weights](../../docs/WEIGHTS.md). Use fresh directories for this build. "
     <<"The source preparation step checks the original engine patches first.\n\n"
     <<"~~~bash\n(\n  set -eu\n"
     <<"  export SRC_DIR=\"$PWD/work/"<<dir<<"\"\n"
     <<"  export BUILD_DIR=\"$PWD/build/"<<dir<<"\"\n"
     <<"  native/build/prepare --out \"$SRC_DIR\" "<<(laguna?"gufo muse laguna":engine+" muse")<<"\n";
    for(const auto& layer:layers)
        s<<"  bash experiments/read-ahead/apply.sh \"$SRC_DIR/"<<engine<<"\" "<<layer<<"\n";
    if(laguna)s<<"  bash tools/build.sh gufo\n";
    s<<"  bash tools/build.sh "<<engine<<"\n)\n~~~\n\n"
     <<"Set `ROOT` and `RAIL` and follow the [two-host setup](../../docs/RUN.md) for "
     <<(laguna?"Laguna":"Gufo")<<". Preview the command on each host. "
     <<"Use `rank0` on A and `rank1` on B. To start, append `--run` on A first, then on B.\n\n"
     <<"~~~bash\nROLE=rank0  # rank1 on B\n"
     <<"native/build/launch "<<model<<" \"$ROLE\" --root \"$ROOT\" --rail \"$RAIL\" \\\n"
     <<"  --build \"$PWD/build/"<<dir<<"\" --read-ahead "<<profile<<"\n~~~\n";
    const auto& flags=spec.at("settings");
    if(!flags.empty()){
        s<<"\nThe launcher adds these settings to the original preset on both hosts.\n\n~~~text\n";
        for(const auto& [key,v]:flags.items()){
            const auto value=str(v);
            require(identifier(key)&&identifier(value),"invalid recipe setting");
            s<<key<<"="<<value<<"\n";
        }
        s<<"~~~\n";
    }
    s<<"\n</details>\n";
    return s.str();
}
Text tuning(const Json& report,const Json& choices,bool ru) {
    const auto runs=std::to_string(count(report.at("runs")));
    const auto answers=std::to_string(count(report.at("responses")));
    auto delta=[&](View model,View start,View candidate,View suite,View stage="repeat") {
        const auto n=suite=="holdout"?24U:20U;
        std::optional<double> value;
        for(const auto& row:report.at("comparisons")){
            if(str(row.at("model"))!=model || str(row.at("from"))!=start ||
               str(row.at("to"))!=candidate || str(row.at("stage"))!=stage ||
               str(row.at("suite"))!=suite || count(row.at("n"))!=n) continue;
            require(!value && count(row.at("matched"))==n,"comparison mismatch");
            value=real(row.at("delta_pct"));
        }
        require(value.has_value(),"missing comparison in study summary");
        return *value;
    };
    const auto overall=delta(uncensored,"base","size3","short");
    const auto adaptive=delta(uncensored,"line8","size3","short");
    const auto transfer=delta(uncensored,"base","size3","holdout","verify");
    const auto short_gain=delta(q4,"base","line8","short");
    const auto holdout=delta(q4,"base","line8","holdout","verify");
    const auto reused=delta(q4,"base","line8","holdout");
    const auto q2_total=delta("qwen38-flash-next-q2","base","line6","short");
    const auto q2_stride=delta("qwen38-flash-next-q2","built6","line6","short");
    const auto flash=delta("qwen38-flash-next-q4","base","width-fixed","short");
    const auto second=delta("qwen38-flash-next-q4","base","width-fixed","short","combine");
    const auto policy=delta("qwen38-flash-next-q4","width-default","width-fixed","short");
    auto change=[&](double value){return Text(value>=0?"+":"−")+fmt(std::abs(value),ru)+"%";};
    auto form=[](u64 n,View one,View few,View many) {
        if(n%100>=11&&n%100<=14) return Text(many);
        if(n%10==1) return Text(one);
        return Text(n%10>=2&&n%10<=4?few:many);
    };
    std::ostringstream other;
    if(choices.contains("qwen38-27b")){
        constexpr View model="qwen38-27b";
        const auto key=str(choices.at(model));
        const auto effect=delta(model,"base",key,"short");
        other<<"**Qwen3.8 27B** · `"<<key<<"` · **"<<change(effect)<<"**. ";
        if(key=="both-full"){
            other<<tr(ru,"In the same build, [changing just the GPU workgroups](experiments/read-ahead/sliced/#both-orders) gave ",
                      "В одной сборке [подбор сетки для двух типов матриц](experiments/read-ahead/sliced/#both-orders) дал ")
                 <<"**"<<change(delta(model,"slice-control",key,"short"))<<"**.";
        }else{
            other<<tr(ru,"[See the weight reads and draft cost tests.](experiments/read-ahead/dense/)",
                         "[Чтение весов и стоимость черновика](experiments/read-ahead/dense/)");
        }
        other<<"\n\n";
    }
    if(choices.contains(glm)){
        const auto key=str(choices.at(glm));
        other<<"**GLM-5.3 Flash** · `"<<key<<"` · **"<<change(delta(glm,"base",key,"short"))<<"**. ";
        if(key!="compiled"){
            other<<tr(ru,"[Changing the read limits](experiments/read-ahead/laguna/) in the same build gave ",
                         "В одной сборке [настройка чтения весов](experiments/read-ahead/laguna/) дала ")
                 <<"**"<<change(delta(glm,"compiled",key,"short"))<<"**.";
        }else{
            other<<tr(ru,"[Projection and router budget tests](experiments/read-ahead/laguna/)",
                         "[Лимиты для проекций и выбора экспертов](experiments/read-ahead/laguna/)");
        }
        other<<"\n\n";
    }
    if(choices.contains(muse)){
        const auto key=str(choices.at(muse));
        other<<"**Muse Glimmer 1.5 30B** · `"<<key<<"` · **"<<change(delta(muse,"base",key,"short"))<<"**. "
             <<tr(ru,"[INT4 reads and draft cost](experiments/read-ahead/gufo/#muse-glimmer-15-30b)",
                     "[Чтение INT4 и стоимость черновика](experiments/read-ahead/gufo/#muse-glimmer-15-30b)")<<"\n\n";
    }
    if(ru) return "**Qwen4 35B Uncensored** · **"+change(overall)+"** на коротких ответах. Для **Qwen4 A3B** получили **"+
        change(short_gain)+"**. После загрузки и прогрева модели на [12 других задачах](experiments/read-ahead/README.ru.md#проверка-на-других-задачах) "
        "прирост составил **"+change(transfer)+"** и **"+change(holdout)+"** соответственно. "
        "Когда первый проход шёл после длинной серии, у A3B вышло **"+change(reused)+"**.\n\n"
        "<details>\n<summary>Что дали отдельные изменения в движках</summary>\n\n"
        "**Qwen4 Uncensored** · при той же сборке и шаге чтения переход с фиксированного "
        "[лимита на переменный](experiments/read-ahead/README.ru.md#как-меняется-лимит-у-uncensored) дал **"+change(adaptive)+"**.\n\n"
        "**Flash Next Q2** прибавила **"+change(q2_total)+"** с лимитом 6 МиБ. На одной сборке "
        "[смена шага чтения](experiments/read-ahead/payload/#change-the-stride) дала **"+change(q2_stride)+"**.\n\n"
        "**Flash Next Q4** прибавила **"+change(flash)+"** к исходному профилю. "
        "[Повторный тест](experiments/read-ahead/price/#combining-both-changes-on-flash-next-q4) дал **"+change(second)+
        "**. При одинаковом чтении весов "
        "[выбор длины черновика](experiments/read-ahead/price/#both-orders-on-flash-next-q4) "
        "дал **"+change(policy)+"**. На Q2 и обеих Qwen4 он замедлял генерацию.\n\n"
        +other.str()+"</details>\n\n"
        "[Все серии](experiments/read-ahead/README.ru.md) · "+runs+
        form(count(report.at("runs"))," запуск"," запуска"," запусков")+", "+answers+
        form(count(report.at("responses"))," ответ"," ответа"," ответов")+
        " · [Патчи и запуск](experiments/read-ahead/METHOD.md) · "
        "[Данные](experiments/read-ahead/summary.json)";
    return "**Qwen4 35B Uncensored** gained **"+change(overall)+"** on short answers and **Qwen4 A3B** gained **"+
        change(short_gain)+"**. On [twelve other prompts](experiments/read-ahead/#transfer-to-other-prompts) after "
        "a fresh load and warm-up, the gains were **"+change(transfer)+"** and **"+change(holdout)+"** respectively. "
        "When the forward pass followed a longer workload, A3B scored **"+change(reused)+"**.\n\n"
        "<details>\n<summary>What each engine change contributed</summary>\n\n"
        "**Qwen4 Uncensored** · With the build and stride held fixed, the switch from a fixed to "
        "an [adaptive read limit](experiments/read-ahead/#sizing-each-read-on-uncensored) gave **"+change(adaptive)+"**.\n\n"
        "**Flash Next Q2** gained **"+change(q2_total)+"** with a 6 MiB limit. "
        "[Changing just the stride](experiments/read-ahead/payload/#change-the-stride) in the same build gave **"+
        change(q2_stride)+"**.\n\n"
        "**Flash Next Q4** gained **"+change(flash)+"** over its original profile and **"+change(second)+
        "** in a [second test](experiments/read-ahead/price/#combining-both-changes-on-flash-next-q4). "
        "With the same weight reads, "
        "[choosing the draft length](experiments/read-ahead/price/#both-orders-on-flash-next-q4) "
        "added **"+change(policy)+"**. It slowed down Q2 and both Qwen4 models.\n\n"
        +other.str()+"</details>\n\n"
        "[Full study](experiments/read-ahead/) · "+runs+" runs, "+answers+
        " responses · [Patches and commands](experiments/read-ahead/METHOD.md) · "
        "[Data](experiments/read-ahead/summary.json)";
}
}  // namespace st::pages
