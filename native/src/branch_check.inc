// SPDX-License-Identifier: MIT
// Validate the independent switching experiment. Admission uses this set
// and its own fixed thresholds, separate from the 14-turn screening test.
namespace st::dialogue {
namespace {
// Check the ordinary API replay independently of the 72 history lookups.
// Comparing response digests catches changes even when both pass a rubric.
struct General {
    drafts::Pair all, speed, fresh, repeat;
    double rate[2]{};
};
General check_general(const Json& trial, const Text& alias, const Text& family){
    require(trial.size()==3,"invalid API block");
    for(auto mode:{"off","ram"})check_memory(trial.at(mode),true);
    const auto& samples=trial.at("samples");
    const auto jobs=Suite{}.plan(alias,family,"api",0);
    const size_t count_speed=family=="muse"?10:20;
    require(samples.is_array() && jobs.size()==count_speed+53 &&
            jobs.front().at("task")=="warm" && jobs.size()==samples.size()+1,
            "incomplete ordinary API replay");
    General out;
    std::vector<double> rates[2];
    std::set<Text> inputs;
    for(size_t i=0;i<samples.size();++i){
        const auto& entry=samples.at(i);
        const auto& job=jobs.at(i+1);
        const auto& body=job.at("body");
        const auto task=str(job.at("task"));
        const auto limit=count(body.at("max_tokens"));
        const auto prompt=count(entry.at("prompt"));
        require(prompt && limit && entry.size()==5 && entry.at("task")==task &&
                body.at("temperature")==0 && sha256(body.dump())==str(entry.at("request")),
                "ordinary API input changed");
        auto read=[&](View key,unsigned side){
            auto v=entry.at(Text(key));
            const auto first=real(v.at("first")), last=real(v.at("last"));
            const auto n=count(v.at("tokens")), hit=count(v.at("cached"));
            require(v.size()==15 && first>0 && last>=first && real(v.at("seconds"))>=last &&
                    count(v.at("chars"))<=(u64{1}<<30) && hit<=prompt &&
                    count(v.at("processed"))==prompt-hit &&
                    (count(v.at("reason_chars"))==0)==(v.at("reason")==sha256("")),
                    "invalid API accounting");
            if(i<count_speed){
                require(limit==320 && n==320 && last>first,"short timing sample");
                rates[side].push_back(319.0/(last-first));
            }
            v.erase("chars");
            v.erase("last");
            v.erase("processed");
            v.at("cached")=0; // Hits are allowed to differ across cache policies.
            return v;
        };
        const auto a=read("off",0), b=read("ram",1);
        require(entry.at("off").at("chars")==entry.at("ram").at("chars"),
                "API output length changed");
        drafts::verify_pair(a,b,limit,task);
        out.all.append(a,b);
        if(i<count_speed){
            out.speed.append(a,b);
            const bool first=inputs.insert(str(entry.at("request"))).second;
            (first?out.fresh:out.repeat).append(a,b);
        }
    }
    for(unsigned side:{0U,1U}){
        auto& v=rates[side];
        std::sort(v.begin(),v.end());
        out.rate[side]=(v.at(count_speed/2-1)+v.at(count_speed/2))/2;
    }
    require(out.fresh.n==10 && out.repeat.n==count_speed-10,"ordinary API mix changed");
    require(out.all.patch.seconds<=1.03*out.all.base.seconds &&
            out.rate[1]>=0.98*out.rate[0] &&
            out.speed.patch.median_first()<=out.speed.base.median_first()+0.015,
            "ordinary API regression");
    return out;
}

// Compare the two builds again, this time holding the snapshot budget fixed.
// The code-only run has its own server processes, order, timings and counters.
struct ForkEffect {
    drafts::Pair total;
    drafts::Pair order[2], edit[2];
    drafts::Pair direct, back, fresh;
};
double quantile90(const drafts::Timing&);
ForkEffect same_memory(const Json& study,const Json& reference,bool flash) {
    require(study.size()==2 && count(study.at("gib_per_rank"))==(flash?2U:1U),"cache capacity changed");
    const auto& runs=study.at("runs");
    require(runs.is_array() && runs.size()==2,"missing same-memory trial");
    ForkEffect result;
    size_t hits[2]{};
    for(size_t i=0;i<2;++i){
        const auto& original=reference.at(i);
        const auto& trial=runs.at(i);
        const auto& samples=trial.at("samples");
        require(trial.size()==5 && trial.at("seed")==original.at("seed") &&
                trial.at("order")==original.at("order") && samples.is_array() &&
                samples.size()==36,"different crossover");
        for(auto mode:{"stock","patched"})check_memory(trial.at(mode),true);
        for(size_t j=0;j<samples.size();++j){
            const auto& r=samples.at(j);
            const auto& ref=original.at("samples").at(j);
            const auto& task=ref.at("task");
            require(r.size()==(flash?3U:4U) && r.at("request")==ref.at("request"),"unmatched control");
            const auto prompt=count(ref.at("prompt"));
            const auto a=response(r.at("stock"),prompt), b=response(r.at("patched"),prompt);
            drafts::verify_pair(a,b,35,str(task));
            drafts::verify_pair(response(ref.at("ram"),prompt),b,35,str(task));
            if(flash){
                const auto& group=ref.at("group");
                (group=="new"?result.fresh:group=="direct"?result.direct:result.back).append(a,b);
            }else{
                require(a.at("ok")==true,"incorrect control response");
                const auto& saves=r.at("captures");
                require(saves.is_array() && saves.size()==2 &&
                        count(saves.at(0))==(task=="build_x0"?2U:1U) && count(saves.at(1))==1,
                        "capture schedule changed");
            }
            hits[0]+=count(r.at("stock").at("cached"))>0;
            hits[1]+=count(r.at("patched").at("cached"))>0;
            result.total.append(a,b);
            result.order[i].append(a,b);
            if(task=="build_x0")result.edit[i].append(a,b);
        }
        if(flash)continue;
        const auto& t=result.edit[i];
        require(t.n==1 && t.patch.median_first()<0.85*t.base.median_first() &&
                result.order[i].saved()>0,"short-fork improvement not reproduced");
    }
    require(hits[0]==64 && hits[1]==64,"different prefix hit count");
    if(flash){
        const auto& d=result.direct;
        require(d.n==37 && result.back.n==27 && result.fresh.n==8 &&
                d.patch.median_first()<=0.97*d.base.median_first() &&
                quantile90(d.patch)<=1.05*quantile90(d.base) &&
                result.fresh.patch.median_first()<=1.05*result.fresh.base.median_first() &&
                result.back.patch.median_first()<=1.20*result.back.base.median_first() &&
                result.total.patch.seconds<=1.03*result.total.base.seconds,
                "same-cache comparison failed");
    }
    return result;
}

// These 56 prompts were also used to measure the original engine pair.
// Check both newly captured responses against the then-published result.
// Keep cache hits out of output equality but account for every input token.
drafts::Pair replay_check(const Json& runs,const Text& id) {
    const auto prior=json(location().parent_path()/"engine-pairs/results"/(id+".json"));
    const auto alias=str(prior.at("alias")), family=str(prior.at("family"));
    require(runs.is_array() && runs.size()==2 && prior.at("runs").size()==2,"missing mixed trial");
    Suite suite;
    drafts::Pair out;
    for(size_t i=0;i<2;++i){
        const auto& original=prior.at("runs").at(i);
        const auto& run=runs.at(i);
        const auto& rows=run.at("samples");
        require(run.size()==5 && run.at("seed")==original.at("seed") &&
                run.at("order")==original.at("order") && rows.is_array() && rows.size()==28 &&
                original.at("samples").size()==28,"invalid mixed replay order");
        for(auto mode:{"stock","patched"})check_memory(run.at(mode),true);
        for(size_t j=0;j<rows.size();++j){
            const auto& r=rows.at(j);
            const auto& ref=original.at("samples").at(j);
            const auto task=str(ref.at("task"));
            const auto fixture=fixed_task(suite,alias,family,task,static_cast<unsigned>(count(run.at("seed"))));
            const auto& body=fixture.spec.at("body");
            const auto prompt=count(r.at("prompt"));
            const auto limit=count(body.at("max_tokens"));
            require(r.size()==4 && r.at("request")==ref.at("request") && prompt==count(ref.at("prompt")) &&
                    r.at("request")==sha256(body.dump()) && body.at("temperature")==0,"mixed prompt changed");
            auto normalize=[&](const Text& key){
                auto t=r.at(key);
                const auto n=count(t.at("cached"));
                require(t.size()==13 && n<=prompt && count(t.at("processed"))==prompt-n,
                        "mixed token budget changed");
                t.erase("processed");t.at("cached")=0;
                return t;
            };
            const auto a=normalize("stock"),b=normalize("patched");
            drafts::verify_pair(a,b,limit,task);
            drafts::verify_pair(ref.at("patch"),b,limit,task);
            out.append(a,b);
        }
    }
    require(out.n==56 && out.saved()>=-3 && out.patch.rate()>=0.98*out.base.rate(),
            "mixed replay outside measured limits");
    return out;
}

struct SwitchRun {
    drafts::Pair mixed;
    ForkEffect effect;
    General ordinary;
    drafts::Pair all,ab,ba,initial,direct,back;
    size_t saved=0;
};
double quantile90(const drafts::Timing& time) {
    auto values=time.first;
    require(!values.empty(),"empty timing group");
    std::sort(values.begin(),values.end());
    return values.at((9*values.size()+9)/10-1);
}
SwitchRun read_switch(const Json& data,const Study& baseline){
    const bool flash=one_of(baseline.id,{"flash-q2","flash-q4"});
    // The second pass has its own patched 20-request screen. Keep the
    // unchanged baseline report available for comparison with the first pass.
    const auto screen=flash?inspect(data.at("screen")):baseline;
    require(screen.id==baseline.id && screen.model==baseline.model &&
            (!flash || (screen.ab.saved()>20 && screen.ba.saved()>20)),"wrong screen");
    const auto alias=str(data.at("alias")),family=str(data.at("family"));
    const auto it=std::find_if(std::begin(profiles),std::end(profiles),[&](const Profile& p){
        return p.alias==alias && p.id==screen.id && p.model==screen.model && p.family==family;
    });
    const bool fork=screen.id=="muse";
    require((flash || fork || screen.id=="deepseek") && it!=std::end(profiles) &&
            data.size()==(flash?9U:fork?7U:6U) && data.at("model")==screen.model &&
            count(data.at("allocated_gib"))==(flash?2U:1U) && !screen.existing && screen.gib==2,
            "different switching profile");
    require(screen.all.ok>=18 && screen.initial.ok==6 && screen.all.saved()>=20 &&
            screen.direct.patch.median_first()<=1.05*screen.direct.base.median_first() &&
            3*screen.branch.patch.median_first()<=screen.branch.base.median_first(),"screen not met");
    const auto& runs=data.at("runs");
    require(runs.is_array() && runs.size()==2,"missing order");
    SwitchRun result;
    std::set<Text> inputs;
    Suite suite;
    for(size_t i=0;i<2;++i){
        const auto& trial=runs.at(i);
        const auto& samples=trial.at("samples");
        const auto seed=(fork || flash)?(i?3331U:8779U):(i?2551U:8161U);
        require(trial.size()==5 && trial.at("order")==Text(i?"BA":"AB") && count(trial.at("seed"))==seed &&
                samples.is_array() && samples.size()==36,"switching schedule changed");
        for(auto mode:{"off","ram"})check_memory(trial.at(mode),true);
        std::istringstream file(read_file(location()/(i?"second.txt":"first.txt")));
        Text name;
        require((file>>name) && name=="warm","missing first warm-up");
        Json previous=Json::array();
        std::map<char,unsigned> next;
        for(const auto& item:samples){
            require((file>>name) && name==str(item.at("task")) && item.size()==6,"turn missing or reordered");
            const auto def=build_history(name,seed);
            require(def.depth==next[def.project]++,"history gap");
            const auto fixture=fixed_task(suite,alias,family,name,seed);
            const auto& body=fixture.spec.at("body");
            const auto& history=body.at("messages");
            const auto hash=sha256(body.dump());
            require(item.at("request")==hash && inputs.insert(hash).second &&
                    body.at("temperature")==0 && body.at("max_tokens")==35 && history.size()==2*def.depth+1,
                    "changed build request");
            const auto n=count(item.at("prompt"));
            require(n>0,"empty request");
            const auto a=response(item.at("off"),n),b=response(item.at("ram"),n);
            drafts::verify_pair(a,b,35,name);
            require((count(a.at("reason_chars"))==0)==(a.at("reason")==sha256("")),"reasoning differs");
            const Text expected=def.id(def.index(def.depth));
            require(matches_reference(a,expected)==a.at("ok"),"build grade mismatch");
            if(def.depth==0 || def.project=='x')require(a.at("ok")==true,"new or corrected value missed");
            result.all.append(a,b);
            (i==0?result.ab:result.ba).append(a,b);
            const bool linear=!previous.empty() && history.size()==previous.size()+2 &&
                              std::equal(previous.begin(),previous.end(),history.begin());
            const bool start=history.size()==1;
            const Text group=start?"new":linear?"direct":"return";
            require(item.at("group")==group,"incorrect turn category");
            (start?result.initial:linear?result.direct:result.back).append(a,b);
            if(!start && !linear)result.saved+=count(item.at("ram").at("cached"))>0;
            previous=history;
        }
        require(!(file>>name),"unmeasured build requests");
    }
    const auto& d=result.direct;
    require(inputs.size()==72 && result.all.ok>=66 && result.initial.n==8 &&
            result.back.n==27 && result.saved>=24 && d.n==37 &&
            result.ab.saved()>20 && result.ba.saved()>20 &&
            3*result.back.patch.median_first()<=result.back.base.median_first() &&
            d.patch.median_first()<=1.05*d.base.median_first() &&
            quantile90(d.patch)<=1.15*quantile90(d.base) &&
            d.patch.seconds<=1.05*d.base.seconds &&
            result.initial.patch.median_first()<=1.08*result.initial.base.median_first(),
            "switching performance gate not met");
    if(fork || flash)result.effect=same_memory(data.at("equal_cache"),runs,flash);
    if(flash)result.mixed=replay_check(data.at("compatibility"),screen.id);
    result.ordinary=check_general(data.at("ordinary"),alias,family);
    return result;
}
}
void verify_switch(const Json& data,const Study& screen){(void)read_switch(data,screen);}
Text branch_summary(const List& list,bool ru){
    std::ostringstream s;
    s<<(ru?"[Возврат к диалогу](experiments/dialogue/README.ru.md#задержка-при-смене-ветки) · "
           "У Qwen3.8 Flash Next с патчами C++ и кэшем 2 ГиБ на GPU сократилось ожидание первого видимого текста. "
           "Медиана по 27 возвратам"
          :"[Resuming a conversation](experiments/dialogue/README.md#branch-latency) · "
           "Qwen3.8 Flash Next with C++ patches and 2 GiB of cache per GPU displayed the first text sooner. "
           "Median across 27 returns");
    unsigned rows=0;
    for(const auto& item:list){
        if(!one_of(item.id,{"flash-q2","flash-q4"}))continue;
        const auto path=location()/"switches"/(item.id+".json");
        if(!fs::exists(path))continue;
        const auto trial=read_switch(json(path),item);
        const auto& back=trial.back;
        require(back.n==27 && back.patch.median_first()<back.base.median_first(),"unexpected branch summary");
        s<<(rows?", ":" · ")<<(item.id=="flash-q2"?"Q2":"Q4")<<" **"
         <<num(1000*back.base.median_first(),ru,0)<<" → "<<num(1000*back.patch.median_first(),ru,0)
         <<(ru?" мс**":" ms**");
        ++rows;
    }
    require(rows,"missing Flash Next results");
    return s.str()+".";
}
Text switches(const List& list,bool ru){
    std::ostringstream s,api,effect;
    s<<(ru?"| Модель | Верно | Прямые, мс | Возврат, мс | Попадания | Всего, с | Экономия |"
          :"| Model | Correct | Direct, ms | Return, ms | Hits on return | Total, s | Saved |")
     <<"\n| :-- | --: | --: | --: | --: | --: | --: |";
    api<<(ru?"| Модель | Совпало | Генерация, ток/с | Новые, мс | Повторы, мс | Всего, с |"
            :"| Model | Matched | Generation, tok/s | New, ms | Repeat, ms | Total, s |")
       <<"\n| :-- | --: | --: | --: | --: | --: |";
    unsigned rows=0;
    for(const auto& screen:list){
        const auto path=location()/"switches"/(screen.id+".json");
        if(!fs::exists(path))continue;
        const auto trial=read_switch(json(path),screen);
        const auto& ordinary=trial.ordinary;
        s<<"\n| ["<<screen.model<<"](switches/"<<screen.id<<".json) | "<<trial.all.ok<<"/72 | ";
        for(auto* p:{&trial.direct,&trial.back}){
            s<<num(p->base.median_first()*1000,ru,1)<<" → "<<num(p->patch.median_first()*1000,ru,1)<<" | ";
        }
        s<<trial.saved<<"/27 | "<<num(trial.all.base.seconds,ru)<<" → "<<num(trial.all.patch.seconds,ru)
         <<" | **"<<num(trial.all.saved(),ru,1)<<"%** |";
        api<<"\n| "<<screen.model<<" | "<<ordinary.all.n<<"/"<<ordinary.all.n<<" | "
           <<num(ordinary.rate[0],ru)<<" → "<<num(ordinary.rate[1],ru)<<" | "
           <<num(1000*ordinary.fresh.base.median_first(),ru,1)<<" → "
           <<num(1000*ordinary.fresh.patch.median_first(),ru,1)<<" | ";
        if(ordinary.repeat.n)api<<num(1000*ordinary.repeat.base.median_first(),ru,1)<<" → "
                                 <<num(1000*ordinary.repeat.patch.median_first(),ru,1);
        else api<<"—";
        api<<" | "<<num(ordinary.all.base.seconds,ru)<<" → "<<num(ordinary.all.patch.seconds,ru)<<" |";
        if(trial.effect.direct.n){
            const auto& e=trial.effect;
            effect<<"\n\n**"<<screen.model
                  <<(ru?" при равном кэше · только C++**\n\n":" with the same cache · C++ only**\n\n")
                  <<(ru?"На каждом GPU по 2 ГиБ. У обеих сборок по 64 попадания. Все 72 ответа совпали."
                        :"2 GiB per GPU. Both builds had 64 hits. All 72 responses matched.")
                  <<(ru?"\n\n| До первого текста | Базовая, мс | С патчем, мс |"
                        :"\n\n| Time to first text | Stock, ms | Patched, ms |")
                  <<"\n| :-- | --: | --: |";
            auto row=[&](View name,const drafts::Pair& p,bool tail=false){
                auto latency=[&](const auto& t){return num(1000*(tail?quantile90(t):t.median_first()),ru,1);};
                effect<<"\n| "<<name<<" | "<<latency(p.base)<<" | "<<latency(p.patch)<<" |";
            };
            row(ru?"Продолжение, медиана":"Direct, median",e.direct);
            row(ru?"Продолжение, p90":"Direct, p90",e.direct,true);
            row(ru?"Возврат, медиана":"Return, median",e.back);
            row(ru?"Новая ветка, медиана":"New branch, median",e.fresh);
            effect<<(ru?"\n\nСуммарное время 72 запросов **":"\n\nElapsed time for all 72 requests **")
                  <<num(e.total.base.seconds,ru)<<" → "<<num(e.total.patch.seconds,ru)
                  <<(ru?" с**.":" s**.");
            const auto& m=trial.mixed;
            effect<<(ru?" Отдельный прогон текста, данных и инструментов дал ":" A separate run of text, data and tool calls matched ")
                  <<m.n<<"/"<<m.n<<(ru?" совпадений, верно ":" responses. Correct in both builds ")
                  <<m.ok<<"/"<<m.n<<(ru?". Время ":". Elapsed time ")<<num(m.base.seconds,ru)
                  <<" → "<<num(m.patch.seconds,ru)<<(ru?" с.":" s.");
        }
        if(screen.id=="muse"){
            const auto& test=trial.effect;
            const auto& both=test.total;
            effect<<(ru?"\n\n**Muse при равном кэше · только C++**\n\n"
                      :"\n\n**Muse with the same cache · C++ only**\n\n");
            effect<<(ru?"По 1 ГиБ на каждом GPU, по 64 попадания. Все 72 ответа совпали. Время серии "
                       :"1 GiB per GPU and 64 hits on each build. All 72 responses matched. Elapsed time ")
                  <<"**"<<num(both.base.seconds,ru)<<" → "<<num(both.patch.seconds,ru)
                  <<(ru?" с** (−":" s** (−")<<num(both.saved(),ru)<<"%).";
            effect<<(ru?"\n\n| Порядок | Все 36 запросов, с | После правки, с |"
                       :"\n\n| Order | All 36 requests, s | After the edit, s |")
                  <<"\n| :-- | --: | --: |";
            for(size_t i=0;i<2;++i){
                const auto& order=test.order[i];
                const auto& edit=test.edit[i];
                effect<<"\n| "<<(i==0?(ru?"Исходная первой":"Stock first")
                                      :(ru?"С патчем первой":"Patch first"))<<" | "
                      <<num(order.base.seconds,ru)<<" → "<<num(order.patch.seconds,ru)<<" | "
                      <<num(edit.base.median_first(),ru,3)<<" → "<<num(edit.patch.median_first(),ru,3)<<" |";
            }
        }
        ++rows;
    }
    require(rows>0,"no independent history measurements");
    return s.str()+(ru?"\n\n**Обычные запросы API в отдельной серии**\n\n"
                     :"\n\n**Separate ordinary API replay**\n\n")+api.str()+effect.str();
}
Text branch_chart(const List& list,bool ru,bool phone){
    using namespace result_canvas;
    auto word=[=](View en,View local){return Text(ru?local:en);};
    const int w=phone?660:1280, margin=phone?32:48, row=phone?526:320;
    const int top=phone?263:254;
    std::vector<std::pair<Text,SwitchRun>> trials;
    for(const auto& item:list){
        const auto f=location()/"switches"/(item.id+".json");
        if(fs::exists(f))trials.emplace_back(item.model,read_switch(json(f),item));
    }
    require(!trials.empty(),"missing branch report");
    double back_max=0,direct_max=0,total_max=0;

    for(const auto& item:trials){
        const auto& t=item.second;
        back_max=std::max({back_max,t.back.base.median_first(),t.back.patch.median_first()});
        direct_max=std::max({direct_max,t.direct.base.median_first(),t.direct.patch.median_first()});
        total_max=std::max({total_max,t.all.base.seconds,t.all.patch.seconds});
    }
    const int bottom=top+int(trials.size())*row;
    const auto title=word("Resume a branch","Возврат к ветке");
    Canvas c(w,bottom+(phone?105:78),phone,title,
        word("First text on 27 returns and 37 direct turns. Elapsed time for all 72 requests.",
             "Первый текст при 27 возвратах и 37 прямых продолжениях. Полное время 72 запросов."));
    c.text(margin,phone?64:77,phone?42:54,title,ink,"start",750);
    c.text(margin,phone?119:123,phone?25:28,
        word("Two GPUs · Median to first text","Два GPU · Медиана до первого текста"),dim);
    auto label=[&](int x,View text,View color){
        c.box(x,phone?159:155,36,12,color,6);
        c.text(x+49,phone?174:170,phone?24:25,text,dim);
    };
    label(margin,word("Live session","Только сессия"),"url(#warm)");
    label(phone?338:415,word("RAM snapshots","Кэш в памяти"),"url(#cool)");
    c.text(margin,phone?225:223,phone?25:29,
           word("Percent change in time for all 72 requests",
                "Изменение времени всех 72 запросов"),cyan,"start",660);
    int y=top;
    for(const auto& [model,trial]:trials){
        c.box(margin-10,y,w-2*margin+20,row-20,"#1d2138",18);
        const auto name=model.starts_with("Qwen3.8 Flash Next") ? "Qwen3.8 Flash"+model.substr(18) : model;
        const auto caption=name+" · "+(trial.effect.direct.n?"2":"1")+
                           word(" GiB"," ГиБ")+(trial.effect.total.n?" + C++":"");
        c.text(margin+13,y+47,phone?26:32,caption,ink,"start",700);
        c.text(w-margin-12,y+47,phone?28:32,"−"+num(trial.all.saved(),ru,1)+"%",cyan,"end",750,true);
        const int col=(w-2*margin-28)/3;
        auto pair=[&](int i,View caption,double a,double b,double high){
            const int x=margin+14+(phone?0:i*col),v=y+(phone?99+125*i:101);
            const int size=phone?w-2*margin-28:col-32;
            c.text(x,v,phone?25:23,caption,dim);
            auto display=[&](double value,int step,View gradient,View color){
                const int t=v+(phone?27+35*step:39+49*step);
                const int span=size-(phone?148:122);
                const int len=std::lround(span*value/high);
                c.box(x,t-9,span,14,"#323a54",6);
                c.box(x,t-9,len,14,gradient,6);
                c.text(x+size,t+7,phone?26:24,num(value,ru,i==2?2:0),color,"end",660,true);
            };
            display(a,0,"url(#warm)",ember);
            display(b,1,"url(#cool)",cyan);
        };
        pair(0,word("27 returns, ms","27 возвратов, мс"),
             1000*trial.back.base.median_first(),1000*trial.back.patch.median_first(),1000*back_max);
        pair(1,word("37 direct turns, ms","37 продолжений, мс"),
             1000*trial.direct.base.median_first(),1000*trial.direct.patch.median_first(),1000*direct_max);
        pair(2,word("72 requests, seconds","Все 72 запроса, с"),
             trial.all.base.seconds,trial.all.patch.seconds,total_max);
        const auto& at_limit=trial.effect.total;
        auto detail=word("Same engine in both runs","В обеих сериях один и тот же движок");
        if(at_limit.n){
            const auto delta=at_limit.saved();
            detail=word("C++ alone","Только C++")+"   "+
                   num(at_limit.base.seconds,ru)+" → "+num(at_limit.patch.seconds,ru)+
                   word(" s    "," с    ")+(delta>=0?"−":"+")+num(std::abs(delta),ru)+"%";
        }
        c.text(margin+14,y+row-48,phone?24:23,detail,at_limit.n?cyan:dim,"start",600);
        y+=row;
    }
    const auto footer=word("C++ alone uses equal cache limits.","Только C++ — при равном кэше.");
    const auto detail=word("Model load and warm-up excluded.","Загрузка и прогрев исключены.");
    if(phone){
        c.text(margin,bottom+30,24,footer,dim);
        c.text(margin,bottom+68,24,detail,dim);
    }else c.text(margin,bottom+32,24,footer+" "+detail,dim);
    return c.finish();
}
} // namespace st::dialogue
