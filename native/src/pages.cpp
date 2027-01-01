#include "../../experiments/engine-pairs/results.hpp"
#include "../../experiments/edit-cursor/comparison.hpp"
#include "../../experiments/paired-rows/mix_report.hpp"
#include "../../experiments/repeated-edits/results.hpp"
#include "../../experiments/repeated-edits/overview.hpp"
#include "../../experiments/field-transfer/figures.hpp"
#include "../../experiments/field-transfer/engine.hpp"
#include "../../experiments/record-drafts/chart.hpp"
#include "../../experiments/verified-edits/transfer.hpp"
#include "../../experiments/verified-edits/plot.hpp"
#include "../../experiments/expert-tiles/plot.hpp"
#include "../../experiments/paired-upload/matched.hpp"
#include "../../experiments/paired-upload/chart.hpp"
#include "../../experiments/paired-upload/trials.hpp"
// Content-addressed URLs prevent a stale screenshot hiding a newly measured model.
#include "pages.hpp"
#include "scoreboard.hpp"
#include "../../models/deepseek-v41-flash/memory.hpp"
#include "../../models/glm54-pair/allocations.hpp"
#include "replay.hpp"
#include "routes.hpp"
#include "serving.hpp"
#include "readers.hpp"
#include "transfers.hpp"
#include "ds_pair.hpp"
#include "projections.hpp"
#include "sampling.hpp"
#include "ahead_report.hpp"
#include "drafts.hpp"
#include "dialogue.hpp"
#include "startup.hpp"
#include "prompt_partition.hpp"
#include "../../experiments/prompt-partition/row_interval.hpp"
#include "schedule.hpp"
#include "settings.hpp"
#include "loop_history.hpp"
#include "transfer_load.hpp"
#include "../../experiments/paired-load/shared_rows.hpp"
#include "../../experiments/sampled-rows/chart.hpp"
#include "../../experiments/sampled-rows/paired.hpp"
#include "../../experiments/decoding-loops/chart.hpp"
namespace st::pages {
Text region(Text doc,View tag,View body){
    auto open="<!-- "+Text(tag)+" -->",close="<!-- /"+Text(tag)+" -->";
    auto a=doc.find(open),b=doc.find(close);
    require(a!=Text::npos&&b!=Text::npos&&a+open.size()<=b&&doc.rfind(open)==a&&doc.rfind(close)==b,"missing or duplicate marker "+Text(tag));
    doc.replace(a+open.size(),b-a-open.size(),"\n"+Text(trim(body))+"\n");
    return doc;
}
Text current_asset(View doc,View stem){
    auto base="assets/"+Text(stem);std::set<Text> paths;
    size_t i=0;
    while((i=doc.find(base,i))!=View::npos){
        auto start=i;i+=base.size();auto end=doc.find(".svg",i);
        if(end==View::npos)break;
        auto suffix=doc.substr(i,end-i);
        if(suffix.empty()||(suffix.starts_with("-v")&&is_hash(suffix.substr(2),12)))paths.emplace(doc.substr(start,end-start+4));
    }
    require(paths.size()==1,"missing or inconsistent illustration "+Text(stem));return *paths.begin();
}
Text fingerprint(View stem,View body){return "assets/"+Text(stem)+"-v"+sha256(body).substr(0,12)+".svg";}
namespace {
void replace(Text& doc,View old,View next){
    if(old==next)return;
    for(size_t p=0;(p=doc.find(old,p))!=Text::npos;p+=next.size())doc.replace(p,old.size(),next);
}
struct Files{
    std::map<Text,Text> bodies;
    Text& page(const Text& path){
        if(!bodies.contains(path))bodies.emplace(path,read_file(root()/path));
        return bodies.at(path);
    }
    void image(Text& doc,const Text& stem,Text body,const Words& also={}){
        auto url=fingerprint(stem,body);
        replace(doc,current_asset(doc,stem),url);
        for(auto& path:also){
            auto& target=page(path);replace(target,current_asset(target,stem),url);
        }
        bodies[url]=std::move(body);
    }
    void check(bool edit)const{
        for(auto& [name,body]:bodies){
            auto path=root()/name;
            require(relative_name(name)&&fs::canonical(path.parent_path())==path.parent_path(),"invalid output");
            if(fs::exists(fs::symlink_status(path))){
                require(fs::is_regular_file(fs::symlink_status(path)),"unexpected output type");
                if(read_file(path)==body)continue;
            }
            require(edit,name+" is out of date. Run pages --write and review the diff.");
            TempDir temp(path.parent_path());auto copy=temp.path/"ready";
            write_new(copy,body);fs::rename(copy,path);std::cout<<"Updated "<<name<<'\n';
        }
    }
};
void update_profiles(Files& files,const List& reference,const List& entries,const Trials& trials_data,
                     const Json& report){
    const auto profiles=json(root()/"experiments/read-ahead/profiles.json");
    for(const auto& item:entries){
        if(item.id==deep)continue;
        auto t=std::find_if(trials_data.begin(),trials_data.end(),[&](const Trial& p){
            return p.name==item.name;
        });
        if(t==trials_data.end()){
            require(item.profile.empty(),"missing tests for a serving profile");
            continue;
        }
        const bool retested=item.profile=="base";
        require(item.profile.empty()||retested||item.profile==t->profile,"deployment differs from the selected comparison");
        const auto id=Text(item.id);
        auto& doc=files.page("models/"+id+"/README.md");
        const auto key=t->profile;
        auto patch=str(profiles.at(id).at(key).at("patch"));
        std::ostringstream s;
        const auto study="../../experiments/read-ahead/";
        if(!item.profile.empty()){
            const auto prior=std::find_if(reference.begin(),reference.end(),[&](const Entry& p){
                return p.id==item.id;
            });
            require(prior!=reference.end()&&item.checks.has_value(),"missing API reference");
            s<<"## Current two-GPU API\n\n"
             <<"**"<<fmt(item.pair.central())<<" tok/s median** · "<<fmt(item.pair.pooled())
             <<" pooled · "<<fixed(item.pair.first_ms(),0)<<" ms to first token · "<<item.window()<<" context\n\n";
            if(item.id==muse)
                s<<"The chart uses the reference build. The [branch cache and early-edit patch]"
                 <<"(../../experiments/dialogue/README.md#return-to-a-branch-with-1-gib) have a separate comparison.\n\n";
            auto url=[&](bool narrow){
                auto svg=profile_chart(*prior,item,narrow);
                auto path=fingerprint("api-"+id+(narrow?"-small":""),svg);
                files.bodies[path]=std::move(svg);
                return "../../"+path;
            };
            s<<"<picture>\n  <source media=\"(max-width: 600px)\" srcset=\""<<url(true)
             <<"\">\n  <img alt=\"Earlier and current two-GPU API decode rates by prompt\" src=\""<<url(false)
             <<"\">\n</picture>\n\n"
             <<"The same ten prompts were run at two different times. Each answer has 320 tokens. ";
            const auto& a=prior->pair.samples;
            const auto& b=item.pair.samples;
            require(a.size()==b.size()&&!a.empty(),"API comparison needs paired measurements");
            double earlier=0,now=0;
            size_t faster=0;
            for(size_t i=0;i<a.size();++i){
                require(a[i].task==b[i].task&&a[i].tokens==320&&b[i].tokens==320,"API prompt mismatch");
                earlier+=a[i].last;now+=b[i].last;
                if(b[i].rate>a[i].rate)++faster;
            }
            s<<"Across all "<<b.size()<<" requests, median decode went from **"<<fmt(prior->pair.central())
             <<"** to **"<<fmt(item.pair.central())<<" tok/s**. The current API generated tokens faster on "
             <<faster<<" of "<<b.size()<<" requests. Adding up the time from each request to its last token gives "
             <<fmt(earlier)<<" s for the earlier run and "<<fmt(now)<<" s for the current run.\n\n"
             <<"The current profile passed "<<item.checks->first
             <<"/24 graded tasks with reasoning off and "<<item.checks->second<<"/24 with reasoning on. ";
            if(item.id==muse){
                s<<"Muse generated different text in the two API runs. ";
            }
            s<<"To estimate the tuning effect, use the matched engine tests below. They check the output of each response.\n\n";
        }else{
            s<<"## Current two-GPU API\n\n"
             <<"**"<<fmt(item.pair.central())<<" tok/s median** · "<<fmt(item.pair.pooled())
             <<" pooled · "<<fixed(item.pair.first_ms(),0)<<" ms to first token · "<<item.window()<<" context\n\n"
             <<"![Current API decode rates by prompt](../../assets/"<<id<<".svg)\n\n"
             <<"The original preset remains active. The test below runs in isolation.\n\n";
        }
        if(fs::exists(root()/"experiments/verified-drafts/api"/(id+".json"))){
            s<<"[Current API measurements](../../experiments/verified-drafts/api/"<<id<<".json) · "
             <<"[Procedure and patch](../../experiments/verified-drafts/api/). "
             <<"The same model ran on the installed binaries through a loopback endpoint. "
             <<"The engine experiments below retain their original timings.\n\n";
        }
        if(retested){
            s<<"**The original `base` profile is still serving requests.** We measured it again. "
             <<"The earlier and current API results use the same settings. The candidate below was tested separately.\n\n";
            s<<recipe(id,"base",profiles.at(id).at("base"))<<"\n";
        }
        s<<"### Matched engine tests\n\n"
         <<model_trials(report,id,t->profile)<<"\n"
         <<((item.profile.empty()||retested)?"Test":"Serving")<<" profile · `--read-ahead "<<key<<"` · ";
        if(patch=="stock")s<<"Original executable";
        else if(patch=="laguna-q6")s<<"[Dense Q6_K change](../../experiments/glm-q6/)";
        else s<<"[Engine change]("<<study<<patch<<"/)";
        s<<" · [Settings]("<<study<<"profiles.json) · [Build and launch]("<<study
         <<"METHOD.md) · [Results and controls]("<<study<<")\n";
        s<<recipe(id,key,profiles.at(id).at(key));
        doc=region(doc,"profile",s.str());
    }
}
Text highlights(bool ru,const Entry& ds,const Focus& f){
    const auto med=fmt(ds.pair.central(),ru),code=fmt(f.code,ru),prose=fmt(f.prose,ru),all=fmt(ds.pair.pooled(),ru);
    const auto ms=std::to_string(std::lround(ds.pair.first_ms()));
    const auto code_hits=std::to_string(f.fast),prose_hits=std::to_string(f.pass);
    if(ru)return "[Основной замер API](experiments/verified-drafts/api/deepseek-v41-flash.json) · **"+med+
        " ток/с** по медиане 20 ответов. Окно 1М, температура 0, рассуждение выключено. Первый токен за "+ms+
        " мс по медиане.\n\nПо общему времени генерации код дал **"+code+
        "** ток/с, обычный текст **"+prose+"**, весь набор **"+all+
        "**. Порог 50 ток/с достигнут в "+code_hits+" из 8 ответов с кодом и "+prose_hits+
        " из 12 текстовых ответов.";
    return "[Reference API test](experiments/verified-drafts/api/deepseek-v41-flash.json) · **"+med+
        " tok/s** median across 20 responses, with a 1M window, temperature zero and reasoning off. Median time to the first token was "+ms+
        " ms.\n\nPooled throughput reached **"+code+"** tok/s on code, **"+prose+
        "** on prose and **"+all+"** overall. The 50 tok/s threshold was reached by "+code_hits+
        " of 8 code replies and "+prose_hits+" of 12 prose replies.";
}
}
Text model_index(const List& list,const Trials& measurements,bool ru){
    std::ostringstream s;
    s<<tr(ru,"| Model · window | API, tok/s | Serving settings | Controlled test |",
              "| Модель · окно | API, ток/с | Рабочие настройки | Сравнение на стенде |")
     <<"\n| :-- | --: | :-- | :-- |\n";
    for(const auto& model:list){
        const auto dir="models/"+Text(model.id)+"/";
        s<<"| ["<<model.name<<"]("<<dir<<") · "<<model.window()<<" | **"<<fmt(model.pair.central(),ru)<<"** | ";
        if(model.id==glm54){
            s<<"["<<tr(ru,"Settings","Настройки")<<"]("<<dir<<(ru?"README.ru.md":"")
             <<") | ["<<tr(ru,"API capture","Ответы API")<<"]("<<dir<<"measurements.json) |\n";
            continue;
        }
        if(model.id==deep){
            s<<"[DSpark]("<<dir<<"#run-it) | ["<<tr(ru,"Repeated edits","Повторяющиеся правки")
             <<"](experiments/repeated-edits/"<<(ru?"README.ru.md":"README.md")<<") |\n";
            continue;
        }
        const auto link=dir+"#matched-engine-tests";
        if(model.profile=="base")s<<"[`base`]("<<dir<<"#current-two-gpu-api)";
        else if(!model.profile.empty())s<<"[`"<<model.profile<<"`]("<<link<<")";
        else if(model.id==glm)s<<"[Q6_K · 1](experiments/glm-q6/#reproduce)";
        else s<<"["<<tr(ru,"Preset","Базовый профиль")<<"]("<<dir<<"preset.json)";
        auto hit=std::find_if(measurements.begin(),measurements.end(),[&](const Trial& p){
            return p.name==model.name;
        });
        if(hit==measurements.end())s<<" | —";
        else s<<" | [`"<<hit->profile<<"` · "<<(hit->d>0?"+":"")<<fmt(hit->d,ru)<<"%]("<<link<<")";
        s<<" |\n";
    }
    return s.str();
}
void publish(bool edit){
    auto lock=json(root()/"engines/lock.json");
    require(lock.is_object()&&!lock.empty(),"missing engine pins");
    for(auto& [name,entry]:lock.items()){
        auto path=str(entry.at("patch"));
        require(relative_name(path)&&path.starts_with("engines/")&&fs::canonical(root()/path)==root()/path&&
            file_hash(root()/path)==str(entry.at("sha256")),"patch digest mismatch for "+name);
    }
    const auto reference=models();
    const auto runs=json(root()/"experiments/read-ahead/runs.json");
    const auto snapshots=api_snapshots();
    auto list=serving(reference,runs,snapshots);
    const auto report=ahead_report(runs);
    require(report==json(root()/"experiments/read-ahead/summary.json"),"stale read-ahead summary");
    const Json short_profiles={{"qwen38-27b","both-full"},{"qwen4-35b-a3b","line8"},
                               {"qwen4-35b-a3b-uncensored","size3"},
                               {"qwen38-flash-next-q2","line6"},{"qwen38-flash-next-q4","width-fixed"},
                               {"glm53-flash","read8"},
                               {"muse-glimmer-15-30b","stride-draft"}};
    const auto selected=trials(reference,report,short_profiles,"short","repeat");
    const Json long_profiles={{"qwen4-35b-a3b","line8"},{"qwen4-35b-a3b-uncensored","size3"}};
    const Json hold_profiles={{"qwen4-35b-a3b","line8"},{"qwen4-35b-a3b-uncensored","size3"},
                               {"qwen38-flash-next-q2","line6"},
                               {"qwen38-flash-next-q4","width-fixed"},
                               {"muse-glimmer-15-30b","stride-draft"},
                               {"glm53-flash","read8"},
                               {"qwen38-27b","both-full"}};
    const auto longer_runs=trials(reference,report,long_profiles,"long","verify");
    const auto extra_runs=trials(reference,report,hold_profiles,"holdout","verify");
    const auto mixed_runs=trials(reference,report,long_profiles,"holdout","repeat");
    auto it=std::find_if(list.begin(),list.end(),[](auto& m){return m.id==deep;});
    require(it!=list.end(),"missing DeepSeek");
    auto& ds=*it;auto f=focus(ds);
    Files files;
    update_profiles(files,reference,list,selected,report);
    auto sweep=[&](View folder,const Words& names,View baseline,const Words& targets,
                   View stage="sweep",View section="full-runs"){
        Trials rows;
        for(const auto& name:names){
            for(const auto& profile:targets){
                auto one=trials(reference,report,Json{{name,profile}},"short",stage,baseline);
                rows.push_back(one.at(0));
            }
        }
        auto& doc=files.page("experiments/read-ahead/"+Text(folder)+"/README.md");
        doc=region(doc,section,trial_table(rows,false));
    };
    sweep("price",{"qwen4-35b-a3b","qwen4-35b-a3b-uncensored","qwen38-flash-next-q2","qwen38-flash-next-q4"},
          "width-default",{"width-fixed","width-session","width-ratio"});
    sweep("price",{"qwen38-flash-next-q4"},"width-default",
          {"width-fixed","width-session","width-ratio"},"repeat","both-orders");
    sweep("dense",{"qwen38-27b"},"base",{"read3","read8","wide8"});
    sweep("dense",{"qwen38-27b"},"compiled",{"fused20","fused40","fused80"},"sweep","fused");
    sweep("dense",{"qwen38-27b"},"base",{"wide8"},"repeat","wide");
    sweep("gufo",{"qwen38-flash-next-q2"},"compiled6",
          {"step4","step2","groups20","ffn1-next6","ffn3-next8","step4-g20-ffn1"});
    sweep("gufo",{"qwen38-flash-next-q4"},"compiled6",{"step4","step4-half"},"sweep","q4-runs");
    sweep("payload",{"qwen38-flash-next-q2","qwen38-flash-next-q4"},"cover6",
          {"built6","line6","line8","size1","size2","size3","size4"});
    sweep("payload",{"qwen38-flash-next-q2","qwen38-flash-next-q4"},"line8",
          {"size1","size2","size3","size4"},"sweep","adaptive");
    sweep("payload",{"qwen38-flash-next-q2","qwen38-flash-next-q4"},"built6",{"line6"},"repeat","stride");
    {
        auto& payload=files.page("experiments/read-ahead/payload/README.md");
        Trials shortlist,limits;
        for(Text variant:{"q2","q4"}){
            const auto model="qwen38-flash-next-"+variant;
            const Text label=variant=="q2"?"Q2":"Q4";
            auto row=[&](View control,View candidate){
                auto data=trials(reference,report,Json{{model,candidate}},"short","repeat",control);
                return data.at(0);
            };
            for(View candidate:{"built6","line6","line8","size2","size3"}){
                if(variant=="q2"&&candidate=="size2")continue;
                shortlist.push_back(row("cover6",candidate));
            }
            for(View control:{"line6","line8"}){
                for(View candidate:{"size2","size3"}){
                    if(variant=="q2"&&candidate=="size2")continue;
                    auto cell=row(control,candidate);
                    cell.name=label+" · `"+Text(control)+"`";
                    limits.push_back(cell);
                }
            }
        }
        auto matrix=trial_table(limits,false);
        replace(matrix,"| Model | Profile |","| Model · control | Candidate |");
        payload=region(payload,"shortlist",trial_table(shortlist,false));
        payload=region(payload,"limits",matrix);
    }

    sweep("sliced",{"qwen38-27b"},"slice-control",
          {"slice-five","slice-mixed","slice-tile","iq-two","iq-four","both-lite","both-full"});
    sweep("sliced",{"qwen38-27b"},"base",{"wide8"},"verify","stock-again");
    sweep("sliced",{"qwen38-27b"},"wide8",{"slice-control"},"repeat","patched-build");
    sweep("sliced",{"qwen38-27b"},"slice-control",{"both-full","iq-two"},"repeat","short-kernels");

    sweep("laguna",{"glm53-flash"},"base",{"compiled"},"sweep","build-run");
    sweep("laguna",{"glm53-flash"},"compiled",
          {"read6","read8","read1","skip","norouter","line3","line6","line8"});
    sweep("laguna",{"glm53-flash"},"base",
          {"line6","read8","read6","compiled"},"repeat","gl-all");
    sweep("laguna",{"glm53-flash"},"compiled",
          {"line6","read8","read6"},"repeat","gl-controls");

    sweep("gufo",{"muse-glimmer-15-30b"},"base",{"read1","read2","read3","compiled"},"sweep","mu-build");
    sweep("gufo",{"muse-glimmer-15-30b"},"compiled",
          {"step1","step2","step4","step8","line20","line80","half"},"sweep","mu-step");
    sweep("gufo",{"muse-glimmer-15-30b"},"base",{"draft1","draft2","draft3"},"sweep","mu-cost");
    sweep("gufo",{"muse-glimmer-15-30b"},"base",
          {"draft2","draft1","step8","step2","compiled"},"repeat","mu-all");
    sweep("gufo",{"muse-glimmer-15-30b"},"compiled",
          {"step8","step2"},"repeat","mu-controls");

    sweep("dense",{"qwen38-27b"},"wide8",{"draft-30","draft-50","draft-68","draft-85","draft-130"},"sweep","penalty");
    sweep("dense",{"qwen38-27b"},"wide8",{"draft-130","draft-85","draft-68"},"repeat","penalty-again");
    sweep("dense",{"qwen38-27b"},"base",{"draft-130","draft-85","draft-68"},"repeat","penalty-base");
    sweep("gufo",{"muse-glimmer-15-30b"},"base",{"stride-draft"},"repeat","mix-base");
    sweep("gufo",{"muse-glimmer-15-30b"},"step8",{"stride-draft"},"repeat","mix-build");
    sweep("gufo",{"muse-glimmer-15-30b"},"draft2",{"stride-draft"},"repeat","mix-cost");
    sweep("sliced",{"qwen38-27b"},"base",{"both-85","both-130"},"repeat","mix-base");
    sweep("sliced",{"qwen38-27b"},"both-full",{"both-85","both-130"},"repeat","mix-build");
    sweep("sliced",{"qwen38-27b"},"draft-85",{"both-85"},"repeat","mix-cost85");
    sweep("sliced",{"qwen38-27b"},"draft-130",{"both-130"},"repeat","mix-cost130");
    sweep("sliced",{"qwen38-27b"},"both-85",{"both-130"},"repeat","mix-separate");
    sweep("gufo",{"muse-glimmer-15-30b"},"base",{"step8","draft2"},"combine","mix-recheck");
    sweep("sliced",{"qwen38-27b"},"base",{"both-full","draft-85","draft-130"},"combine","mix-recheck");
    auto& price_page=files.page("experiments/read-ahead/price/README.md");
    price_page=region(price_page,"draft-counts",
        draft_counts(reference,json(root()/"experiments/read-ahead/price/drafts.json"),runs.at("runs")));
    auto combined=[&](View before,View after,View stage="repeat"){
        auto pair=trials(reference,report,Json{{"qwen38-flash-next-q4",after}},"short",stage,before).at(0);
        pair.name="`"+Text(before)+"`";
        return pair;
    };
    Trials cross={
        combined("width-default","width-fixed","verify"),
        combined("width-default","width-size3"),
        combined("width-default","width-both"),
        combined("width-fixed","width-both"),
        combined("width-size3","width-both")
    };
    require(cross[0].a==cross[1].a && cross[0].a==cross[2].a &&
            cross[0].b==cross[3].a && cross[1].b==cross[4].a &&
            cross[2].b==cross[3].b && cross[2].b==cross[4].b,"inconsistent Q4 controls");
    auto effects=trial_table(cross,false);
    replace(effects,"| Model | Profile |","| Control | Candidate |");
    price_page=region(price_page,"factorial",effects);
    const auto expanded=add_glm54(list);
    auto& history=files.page("ARCHIVE.md");history=region(history,"archive",archive());
    auto devices=json(root()/"experiments/serving/devices.json");
    auto serving_data=json(root()/"experiments/serving/streams.json");
    const auto draft_runs=drafts::published();
    const auto dialogs=dialogue::published();
    const auto starts=startup::published();
    const auto prompts=root()/"experiments/prompt-partition";
    const auto measured_input=partition::compare(json(prompts/"results/glm.json"),
        json(prompts/"depth/glm.json"),strix_interval::threshold);
    partition::validate(measured_input);
    const auto prompt_modes=paired_settings::verify(json(prompts/"sampling/glm.json"));
    require(prompt_modes.id=="glm","wrong sampling data for GLM");
    const auto block_runs=schedule::results();
    const auto current_runs=engine_pairs::direct(edit_cursor::latest(repeated_edits::latest(field_transfer::latest(schedule::current(draft_runs,block_runs)))));
    const Scoreboard front(list,current_runs);
    drafts::List compared_settings;
    for (const auto& test:block_runs) {
        auto path=root()/"experiments/block-schedule/sampling"/(test.primary.id+".json");
        if (!fs::exists(path)) continue;
        auto v=paired_settings::verify(json(path));
        require(v.id==test.primary.id,"unmatched sampling study");
        compared_settings.push_back(std::move(v));
    }
    require(!compared_settings.empty(),"missing sampling data");
    for(bool ru:{false,true}){
        {
            auto& profile=files.page(ru?"models/glm54-pair/README.ru.md":"models/glm54-pair/README.md");
            const auto stats=json(model_dir(glm54)/"measurements.json");
            const auto row=glm54_api(stats);
            const auto& cfg=stats.at("settings");
            const auto& [direct,thinking]=row.checks.value();
            const auto& smoke=stats.at("sets").at("smoke").at("rows");
            const auto passed=std::count_if(smoke.begin(),smoke.end(),[](const Json& r){return r.at(7).get<bool>();});
            std::vector<double> finish;
            for(const auto& sample:row.pair.samples)finish.push_back(sample.last);
            std::ostringstream s;
            s<<"**"<<fmt(row.pair.central(),ru)<<tr(ru," tok/s median**"," ток/с, медиана**")
             <<" · "<<fixed(row.pair.first_ms(),0)<<tr(ru," ms to first token"," мс до первого токена")
             <<" · "<<fmt(median(finish),ru)<<tr(ru," s to token 320"," с до токена 320")<<"\n\n"
             <<str(stats.at("quant"))<<" · "<<row.window()<<" · "
             <<tr(ru,"[20 answers of 320 tokens](measurements.json), each timed separately.",
                      "[20 ответов по 320 токенов](measurements.json), время каждого замерено отдельно.")<<"\n\n"
             <<tr(ru,"Graded responses","Правильных ответов")<<" · "<<direct<<tr(ru,"/24 direct, ","/24 без рассуждения, ")
             <<thinking<<tr(ru,"/24 with reasoning requested, ","/24 с запросом рассуждения, ")
             <<passed<<tr(ru,"/4 smoke checks.","/4 в короткой проверке.")<<"\n\n"
             <<tr(ru,"To repeat this measurement, use these options with the commands below.",
                     "Для повтора укажите эти параметры в командах ниже.")<<"\n\n"
             <<(cfg.contains("edit")?tr(ru,
               "Build the [sampled patch](../../experiments/verified-edits/) on A before starting the HTTP server.\n\n",
               "Перед запуском HTTP-сервера соберите [вариант sampled](../../experiments/verified-edits/README.ru.md) на A.\n\n"):"")
             <<"```bash\nSET="<<str(cfg.at("set"))<<"\nDRAFT="<<count(cfg.at("draft"))
             <<"\n# "<<tr(ru,"All roles","Для всех процессов")<<"\nwire=(--glm54-wire "<<str(cfg.at("wire"))<<" --glm54-tiles "<<str(cfg.at("tiles"))<<" --glm54-exchange "<<str(cfg.at("exchange"))
             <<")\n# "<<tr(ru,"HTTP server only","Только для HTTP-сервера")
             <<"\nserve=(--glm54-mode "<<str(cfg.at("mode"))<<" --glm54-context "<<row.context
             <<" --glm54-kv "<<str(cfg.at("kv"))<<"\n       --glm54-ubatch "<<count(cfg.at("ubatch"))
             <<" --glm54-cache "<<count(cfg.at("cache"))<<" --glm54-upload "<<str(cfg.at("upload"))
             <<(cfg.contains("edit")?"\n       --glm54-edit sampled --build \"$PWD/build-sampled\"":"")<<")\n```";
            profile=region(profile,"profile",s.str());
            profile=region(profile,"allocations",allocations::table(json(model_dir(glm54)/"hardware.json"),stats,model_dir(glm54),ru));
        }

        auto check=serving::render(reference,serving_data,ru);
        require(check.answers==150&&check.comparisons==70,"incomplete service run");
        auto& holdout=files.page(ru?"experiments/deepseek-projections/README.ru.md":"experiments/deepseek-projections/README.md");
        auto projection=projections(json(root()/"experiments/deepseek-projections/holdout.json"),ru);
        require(projection.answers==48,"incomplete long-form trials");
        holdout=region(holdout,"holdout",projection.comparison);
        auto matrix=projection_trials(json(root()/"experiments/deepseek-projections/streams.json"),ru);
        require(matrix.answers==220,"incomplete kernel trials");
        holdout=region(holdout,"short-repeat",matrix.repeat);
        holdout=region(holdout,"short-sweep",matrix.sweep);
        files.image(holdout,ru?"ds-holdout-ru":"ds-holdout",projection.chart);
        auto& overlap=files.page(ru?"experiments/deepseek-overlap/README.ru.md":"experiments/deepseek-overlap/README.md");
        auto exchanges=exchange_trials(json(root()/"experiments/deepseek-overlap/streams.json"),ru);
        require(exchanges.answers==890,"incomplete exchange trials");
        for(const auto& [label,body]:exchanges.tables)
            overlap=region(overlap,"trial-"+label,body);
        files.image(overlap,ru?"ds-ahead-ru":"ds-ahead",exchanges.chart);
        auto& sampled=files.page(ru?"experiments/deepseek-overlap/SAMPLING.ru.md":"experiments/deepseek-overlap/SAMPLING.md");
        auto requests=sampling(json(root()/"experiments/deepseek-overlap/requests.json"),ru);
        require(requests.answers==390 && requests.graded==520,"incomplete request suite");
        sampled=region(region(sampled,"sample-speed",requests.speeds),"sample-grade",requests.checks);
        auto more=long_exchanges(json(root()/"experiments/deepseek-overlap/long.json"),ru);
        overlap=region(region(overlap,"prefetch-long",more.first),"experts-long",more.second);
        overlap=region(overlap,"extension-long",more.extension);
        auto& pair_page=files.page(ru?"experiments/deepseek-pair/README.ru.md":"experiments/deepseek-pair/README.md");
        auto pair=pair_report(json(root()/"experiments/deepseek-pair/throughput.json"),
                              json(root()/"experiments/deepseek-pair/phases.json"),ru);
        require(pair.answers==210,"incomplete DeepSeek trials");
        pair_page=region(region(pair_page,"transfer",pair.transfer),"width",pair.width);
        pair_page=region(region(pair_page,"verification",pair.second),"current",pair.current);
        pair_page=region(pair_page,"cycles",pair.clocks);
        files.image(pair_page,ru?"ds-cycle-ru":"ds-cycle",pair.chart);
        auto& probe=files.page(ru?"experiments/strix-control/README.ru.md":"experiments/strix-control/README.md");
        auto exchange=transfers(json(root()/"experiments/strix-control/runs.json"),ru);
        probe=region(probe,"transfers",exchange.table);
        files.image(probe,ru?"strix-rdma-ru":"strix-rdma",exchange.chart,Words{ru?"LAB.ru.md":"LAB.md"});
        auto& longer=files.page(ru?"experiments/gufo-cover/long/README.ru.md":"experiments/gufo-cover/long/README.md");
        longer=region(longer,"controls",controls_table(json(root()/"experiments/gufo-cover/long/controls.json"),ru));
        longer=region(longer,"readers",reader_table(json(root()/"experiments/gufo-cover/long/runs.json"),ru));
        auto& current=files.page(ru?"experiments/serving/README.ru.md":"experiments/serving/README.md");
        current=region(region(current,"speeds",check.speeds),"split",check.split);
        current=region(current,"devices",serving::hardware(reference,devices,ru));
        Text suffix=ru?"-ru":"";
        auto& home=files.page(ru?"README.ru.md":"README.md");
        auto& results=files.page(ru?"RESULTS.ru.md":"RESULTS.md");
        auto& archive_page=files.page(ru?"ARCHIVE.ru.md":"ARCHIVE.md");
        auto& doc=files.page(ru?"PATCHES.ru.md":"PATCHES.md");
        doc=region(doc,"patch-map",front.patches(ru));
        doc=region(doc,"response-cost",front.by_task(ru));
        home=region(home,"response-cost",front.contrast(ru));
        home=region(home,"branch-summary",dialogue::branch_summary(dialogs,ru));
        const auto [times,checks]=detailed(list,ru);
        results=region(region(results,"results",times),"quality",checks);
        for(bool software:{false,true}){
            const Text key=software?"patch-speed":"station-speed";
            home=region(home,key,front.takeaway(software,ru));
            for(bool phone:{false,true})
                files.image(home,key+(phone?"-small":"")+suffix,front.chart(software,ru,phone));
        }
        {
            const Text report=ru?"experiments/expert-tiles/README.ru.md":"experiments/expert-tiles/README.md";
            const auto stats=ingest::read(json(root()/"experiments/expert-tiles/prefill.json"));
            auto& detail=files.page(report);
            detail=region(detail,"ingest",ingest::table(stats,ru));
            detail=region(detail,"effects",ingest::effects(stats,ru));
            for(bool phone:{false,true}){
                const auto stem=Text(phone?"glm-input-small":"glm-input")+suffix;
                files.image(files.page(report),stem,ingest::chart(stats,ru,phone));
            }
        }
        {
            const Text report=ru?"experiments/record-drafts/README.ru.md":"experiments/record-drafts/README.md";
            auto& detail=files.page(report);
            const auto trials=fields::check(json(root()/"experiments/record-drafts/times.json"));
            archive_page=region(archive_page,"fields-intro",fields::headline(trials,ru));
            detail=region(detail,"fields-intro",fields::headline(trials,ru));
            detail=region(detail,"fields-filter",fields::filter_case(trials,ru));
            detail=region(detail,"records-total",fields::table(trials,ru));
            detail=region(detail,"records-cases",fields::comparison(trials,ru));
            for(bool phone:{false,true}){
                const auto stem=Text(phone?"glm-fields-small":"glm-fields")+suffix;
                files.image(files.page(report),stem,fields::chart(trials,ru,phone));
            }
        }
        {
            const Text report=ru?"experiments/verified-edits/README.ru.md":"experiments/verified-edits/README.md";
            auto& detail=files.page(report);
            const auto runs=edits::study(json(root()/"experiments/verified-edits/edits.json"));
            detail=region(detail,"edit-summary",edits::summary(runs,ru));
            detail=region(detail,"edit-decode",edits::details(runs,ru));
            detail=region(detail,"edit-tools",edits::tools(runs,ru));
            detail=region(detail,"edit-spans",edits::spans(runs,ru));
            const auto transfers=json(root()/"experiments/verified-edits/transfer.json");
            detail=region(detail,"edit-short",edits::short_report(transfers,ru));
            for(bool phone:{false,true}){
                const auto stem=Text(phone?"glm-edits-small":"glm-edits")+suffix;
                files.image(files.page(report),stem,edits::chart(runs,ru,phone));
            }
        }
        {
            const Text report=ru?"experiments/paired-upload/README.ru.md":"experiments/paired-upload/README.md";
            const auto stats=upload::validate(json(root()/"experiments/paired-upload/starts.json"));
            auto& detail=files.page(report);
            detail=region(detail,"launch-data",upload::table(stats,ru));
            const auto trials=upload::examine(json(root()/"experiments/paired-upload/probes.json"));
            detail=region(detail,"short-draft",upload::comparison(trials,ru));
            const auto trials_ab=upload::route_pairs(json(root()/"experiments/paired-upload/probes.json"),
                                                     json(root()/"experiments/paired-upload/routing.json"));
            detail=region(detail,"group-check",upload::route_table(trials_ab,ru));
            const auto trials_twins=upload::route_pairs(json(root()/"experiments/paired-upload/probes.json"),
                                                        json(root()/"experiments/paired-upload/twins.json"),"IQ2");
            detail=region(detail,"twins-check",upload::route_table(trials_twins,ru));
            const auto checked=upload::matched_api(json(root()/"experiments/paired-upload/reference.json"),
                                                   json(model_dir(glm54)/"measurements.json"));
            detail=region(detail,"api-pair",upload::compare_api_table(checked,ru));
            const auto code=edits::study(json(root()/"experiments/verified-edits/edits.json"));
            archive_page=region(archive_page,"glm-api-result",upload::intro(checked,cycle::overview(),code,ru));
            archive_page=region(archive_page,"glm-starts",upload::summary(stats,ru));
            for(bool phone:{false,true}){
                const auto stem=Text(phone?"glm-start-small":"glm-start")+suffix;
                files.image(files.page(report),stem,upload::chart(stats,ru,phone));
            }
        }
        {
            const Text report=ru?"experiments/decoding-loops/README.ru.md":"experiments/decoding-loops/README.md";
            const auto observations=cycle::overview();
            archive_page=region(archive_page,"glm-checks",cycle::outcome_line(observations,ru));
            for(bool phone:{false,true}){
                const auto stem=Text(phone?"glm-outcomes-small":"glm-outcomes")+suffix;
                files.image(files.page(report),stem,cycle::matrix(observations,ru,phone));
            }
        }
        {
            const Text path=ru?"experiments/sampled-rows/README.ru.md":"experiments/sampled-rows/README.md";
            auto& report=files.page(path);
            const auto stats=sampled_rows::load();
            doc=region(doc,"sampling-summary",sampled_rows::brief(stats,ru));
            report=region(report,"sampling-modes",sampled_rows::table(stats,ru));
            report=region(report,"sampling-edits",sampled_rows::checks(stats,ru));
            report=region(report,"sampling-pooled",sampled_rows::pooled(stats,ru));
            report=region(report,"sampling-paired",sampled_rows::paired(stats,ru));
            for(bool phone:{false,true}){
                const auto stem=Text(phone?"sampling-time-small":"sampling-time")+suffix;
                files.image(files.page(path),stem,sampled_rows::chart(stats,ru,phone));
            }
        }
        {
            const auto stats=history::summarize(json(root()/"experiments/loop-history/samples.json"));
            const Text path=ru?"experiments/loop-history/README.ru.md":"experiments/loop-history/README.md";
            auto& report_doc=files.page(path);
            report_doc=region(report_doc,"history-table",history::table(stats,ru));
            for(bool phone:{false,true}){
                const auto stem=Text(phone?"loop-history-small":"loop-history")+suffix;
                files.image(files.page(path),stem,history::chart(stats,ru,phone));
            }
        }
        {
            const Text path=ru?"experiments/paired-load/README.ru.md":"experiments/paired-load/README.md";
            auto& report=files.page(path);
            const auto stats=relay::verify(json(root()/"experiments/paired-load/starts.json"),strix_relay::kEighths);
            report=region(report,"launch-table",relay::table(stats,ru));
            doc=region(doc,"launch-ready",relay::intro(stats,ru));
            for(bool phone:{false,true}){
                const auto stem=Text(phone?"expert-load-small":"expert-load")+suffix;
                files.image(files.page(path),stem,relay::chart(stats,ru,phone));
            }
        }
        {
            const Text report=ru?"experiments/engine-pairs/README.ru.md":"experiments/engine-pairs/README.md";
            auto& detail=files.page(report);
            detail=region(detail,"engine-pairs",engine_pairs::table(current_runs,ru));
            for(bool phone:{false,true}){
                const auto stem=Text(phone?"engine-time-small":"engine-time")+suffix;
                files.image(detail,stem,engine_pairs::chart(current_runs,ru,phone));
            }
        }
        {
            const Text report=ru?"experiments/edit-cursor/README.ru.md":"experiments/edit-cursor/README.md";
            auto& detail=files.page(report);
            const auto trials=edit_cursor::comparisons();
            detail=region(detail,"cursor-table",edit_cursor::summary(trials,ru));
            for(bool phone:{false,true}){
                const auto stem=Text(phone?"cursor-time-small":"cursor-time")+suffix;
                files.image(files.page(report),stem,edit_cursor::comparison(trials,ru,phone));
            }
            for(const auto& item:edit_cursor::series){
                const auto key=Text(item.id);
                const auto run=edit_cursor::read(item);
                detail=region(detail,"cursor-data-"+key,repeated_edits::details(run,ru));
                for(bool phone:{false,true}){
                    const auto stem="cursor-"+key+(phone?"-small":"")+suffix;
                    files.image(detail,stem,repeated_edits::chart(run,ru,phone));
                }
            }
        }
        {
            const Text report=ru?"experiments/repeated-edits/README.ru.md":"experiments/repeated-edits/README.md";
            auto& detail=files.page(report);
            const auto trials=repeated_edits::published();
            const auto note=repeated_edits::describe(trials,ru);
            doc=region(doc,"edit-results",note);
            detail=region(detail,"edit-results",note);
            detail=region(detail,"edit-table",repeated_edits::details(trials,ru));
            for(bool phone:{false,true}){
                const auto stem=Text(phone?"edit-time-small":"edit-time")+suffix;
                files.image(files.page(report),stem,repeated_edits::chart(trials,ru,phone));
            }
        }
        {
            const Text report=ru?"experiments/field-transfer/README.ru.md":"experiments/field-transfer/README.md";
            auto& detail=files.page(report);
            const auto trials=field_transfer::published();
            const auto note=field_transfer::intro(trials,ru);
            doc=region(doc,"fields-transfer",note);
            detail=region(detail,"fields-transfer",note);
            detail=region(detail,"fields-comparison",field_transfer::details(trials,ru));
            for(bool phone:{false,true}){
                const auto stem=Text(phone?"field-time-small":"field-time")+suffix;
                files.image(files.page(report),stem,field_transfer::chart(trials,ru,phone));
            }
        }
        {
            const Text path=ru?"experiments/paired-rows/mixed.ru.md":"experiments/paired-rows/mixed.md";
            auto& report=files.page(path);
            const auto stats=mixed::studies();
            report=region(report,"mixed-data",mixed::tables(stats,ru));
            for(bool phone:{false,true}){
                const auto stem=Text(phone?"qwen-start-small":"qwen-start")+suffix;
                files.image(files.page(path),stem,mixed::graph(stats,ru,phone));
            }
        }
        {
            const Text path=ru?"experiments/paired-rows/README.ru.md":"experiments/paired-rows/README.md";
            auto& report=files.page(path);
            const auto stats=relay::verify_qwen(json(root()/"experiments/paired-rows/starts.json"));
            report=region(report,"qrows-table",relay::table(stats,ru));
            doc=region(doc,"qrows-ready",relay::intro(stats,ru));
            for(bool phone:{false,true}){
                const auto stem=Text(phone?"qwen-load-small":"qwen-load")+suffix;
                files.image(files.page(path),stem,relay::chart(stats,ru,phone));
            }
        }
        {
            const Text path=ru?"experiments/striped-load/README.ru.md":"experiments/striped-load/README.md";
            auto& report=files.page(path);
            const auto stats=relay::verify_stripes(json(root()/"experiments/striped-load/starts.json"));
            report=region(report,"stripe-table",relay::table(stats,ru));
            doc=region(doc,"stripe-ready",relay::intro(stats,ru));
            for(bool phone:{false,true}){
                const auto stem=Text(phone?"glm-load-small":"glm-load")+suffix;
                files.image(files.page(path),stem,relay::chart(stats,ru,phone));
            }
        }
        for(const auto& item:list)require(snapshots.contains(item.id),"missing reference API series");
        results=region(results,"current-api",tr(ru,
            "[API test and data](experiments/verified-drafts/api/) · The table uses the same 320-token test for each build. "
            "The [dialogue tests](experiments/dialogue/README.md#branch-latency) use 1 GiB per GPU for DeepSeek and Muse and 2 GiB for Flash Next. Muse and Flash Next also have a same-cache C++ comparison.",
            "[Методика и данные API](experiments/verified-drafts/api/) · Таблица основана на едином тесте с ответами по 320 токенов. "
            "В [замерах диалогов](experiments/dialogue/README.ru.md#задержка-при-смене-ветки) использовано по 1 ГиБ на GPU для DeepSeek и Muse и по 2 ГиБ для Flash Next. Для Muse и Flash Next отдельно измерен вклад C++ при равном кэше."));
        {
            Text location=ru?"experiments/verified-drafts/README.ru.md":"experiments/verified-drafts/README.md";
            auto& report_doc=files.page(location);
            auto& block_doc=files.page(Text("experiments/block-schedule/")+(ru?"README.ru.md":"README.md"));
            drafts::List compared;
            for (const auto& pair:block_runs) {
                compared.push_back(pair.primary);
            }
            block_doc=region(block_doc,"schedule-table",drafts::table(compared,ru));
            block_doc=region(block_doc,"schedule-extra",schedule::additional(block_runs,ru));
            block_doc=region(block_doc,"schedule-sampling",paired_settings::summary(compared_settings,ru));
            const auto prior=json(root()/"experiments/block-schedule/previous/deepseek-v41-flash.json");
            const auto scheduled=json(root()/"experiments/paired-load/previous/deepseek-v41-flash.json");
            const auto loader=json(root()/"experiments/field-transfer/previous/deepseek-v41-flash.json");
            const auto prediction=json(root()/"experiments/repeated-edits/previous/deepseek-v41-flash.json");
            const auto rates=deep_pairs(prior,scheduled,ru,&loader,&prediction,&snapshots.at(Text(deep)));
            block_doc=region(block_doc,"schedule-api",rates);
            const auto back=json(root()/"experiments/block-schedule/previous/deepseek-reverse.json");
            const auto orders=deep_orders(scheduled,back,ru);
            block_doc=region(block_doc,"api-orders",orders);
            if(!ru) {
                auto& detail=files.page("experiments/verified-drafts/api/README.md");
                detail=region(detail,"schedule-api",rates);
                detail=region(detail,"api-orders",orders);
            }
            for (bool phone:{false,true}) {
                auto stem=Text(phone?"block-speed-small":"block-speed")+suffix;
                files.image(block_doc,stem,schedule::chart(block_runs,ru,phone));
            }
            report_doc=region(report_doc,"draft-depth",drafts::depth_summary(drafts::published_depth(),ru));
            const auto summary=drafts::summary(draft_runs,ru);
            doc=region(doc,"draft-summary",drafts::summary(current_runs,ru));
            report_doc=region(region(report_doc,"draft-table",drafts::table(draft_runs,ru)),
                              "draft-summary",summary);
            for(bool phone:{false,true}){
                const auto stem=Text(phone?"draft-time-small":"draft-time")+suffix;
                files.image(doc,stem,drafts::chart(current_runs,ru,phone));
                files.image(report_doc,stem,drafts::chart(draft_runs,ru,phone));
                auto grid=Text(phone?"draft-mix-small":"draft-mix")+suffix;
                files.image(report_doc,grid,drafts::by_task(draft_runs,ru,phone));
            }
        }
        {
            Text location=ru?"experiments/prompt-partition/README.ru.md":"experiments/prompt-partition/README.md";
            auto& report=files.page(location);
            report=region(report,"prompt-times",partition::table(measured_input,ru));
            report=region(report,"prompt-tail",partition::tail_table(json(prompts/"depth/glm.json"),
                json(prompts/"tails/glm.json"),ru));
            report=region(report,"prompt-modes",paired_settings::summary({prompt_modes},ru));
            for(bool phone:{false,true}){
                const auto stem=Text(phone?"prompt-time-small":"prompt-time")+suffix;
                files.image(files.page(location),stem,partition::chart(measured_input,ru,phone));
            }
        }
        {
            Text location=ru?"experiments/fast-start/README.ru.md":"experiments/fast-start/README.md";
            auto& timing=files.page(location);
            timing=region(timing,"start-table",startup::table(starts,ru));
            for(bool phone:{false,true}){
                const auto stem=Text(phone?"load-time-small":"load-time")+suffix;
                files.image(files.page(location),stem,startup::chart(starts,ru,phone));
            }
        }
        {
            Text location=ru?"experiments/dialogue/README.ru.md":"experiments/dialogue/README.md";
            auto& timing=files.page(location);
            timing=region(timing,"dialog-table",dialogue::table(dialogs,ru));
            timing=region(timing,"switch-table",dialogue::switches(dialogs,ru));
            for(bool phone:{false,true}){
                const auto stem=Text(phone?"dialogue-time-small":"dialogue-time")+suffix;
                files.image(files.page(location),stem,dialogue::chart(dialogs,ru,phone));
                const auto branch=Text(phone?"branch-time-small":"branch-time")+suffix;
                files.image(files.page(location),branch,dialogue::branch_chart(dialogs,ru,phone));
            }
        }
        if(!ru) {
            auto& profile=files.page("models/deepseek-v41-flash/README.md");
            Text lead=highlights(false,ds,f);
            replace(lead,"experiments/verified-drafts/api/deepseek-v41-flash.json","../../experiments/verified-drafts/api/deepseek-v41-flash.json");
            profile=region(profile,"api-snapshot",lead);
        }
        auto& index=files.page(ru?"MODELS.ru.md":"MODELS.md");
        index=region(index,"model-index",model_index(list,selected,ru));
        index=region(index,"device-memory",memory_table(ru));
        auto& lab=files.page(ru?"LAB.ru.md":"LAB.md");
        const auto speed=fmt(ds.pair.central(),ru);
        const auto api=ru?"[Основной замер API](models/deepseek-v41-flash/) · **"+speed+" ток/с** по медиане 20 ответов. [Обмен между GPU](experiments/deepseek-overlap/README.ru.md) · [Выборка и первый токен](experiments/deepseek-overlap/SAMPLING.ru.md).":
            "[Reference API test](models/deepseek-v41-flash/) · **"+speed+" tok/s** median over 20 answers. [GPU transfers](experiments/deepseek-overlap/) · [Sampling and first-token latency](experiments/deepseek-overlap/SAMPLING.md).";
        lab=region(lab,"current-api",api);
        results=region(region(results,"models",table(list,ru)),"deepseek",highlights(ru,ds,f));
        auto cover="strix-halo"+suffix;
        files.image(home,cover,read_file(root()/current_asset(home,cover)));
        files.image(results,"throughput"+suffix,overview(list,ru,false));
        files.image(results,"deepseek-1214"+suffix,detail(ds,f,ru,false),ru?Words{}:Words{"models/deepseek-v41-flash/README.md"});
        files.image(results,"throughput-small"+suffix,overview(list,ru,true));
        auto& study=files.page(ru?"experiments/read-ahead/README.ru.md":"experiments/read-ahead/README.md");
        // Keep the main page on the deployed sample set. A different workload
        // or a pooled rate belongs in the engine study, never in the API table.
        auto notes=tuning(report,short_profiles,ru);
        replace(notes,"(experiments/read-ahead/README.ru.md#","(#");
        replace(notes,"(experiments/read-ahead/#","(#");
        replace(notes,"[Full study](experiments/read-ahead/)","[All runs](runs.json)");
        replace(notes,"[Все серии](experiments/read-ahead/README.ru.md)","[Все серии](runs.json)");
        replace(notes,"(experiments/read-ahead/","(");
        study=region(study,"engine-notes",notes);
        const auto runs_total=std::to_string(count(report.at("runs")));
        const auto answers_total=std::to_string(count(report.at("responses")));
        const auto intro=ru?
            "**[До и после настройки на двух станциях](experiments/read-ahead/README.ru.md)** · "
            "Сравнили шаг чтения весов, длину черновика и распределение работы на GPU. "
            "В отчёте отдельно показаны короткие и длинные ответы, новые задачи и совпадения результатов.\n\n"
            "[Запуски · "+runs_total+"](experiments/read-ahead/runs.json) · [Ответы · "+answers_total+
            "](experiments/read-ahead/summary.json) · [Патчи и команды](experiments/read-ahead/METHOD.md)" :
            "**[Before and after tuning on two hosts](experiments/read-ahead/)** · "
            "We tested weight read strides, draft length and GPU workgroups. "
            "The study separates short and long answers, new prompts and output matches.\n\n"
            "["+runs_total+" runs](experiments/read-ahead/runs.json) · ["+answers_total+
            " responses](experiments/read-ahead/summary.json) · [Patches and commands](experiments/read-ahead/METHOD.md)";
        doc=region(doc,"read-ahead",intro);
        study=region(study,"short-runs",trial_table(selected,ru));
        study=region(study,"combined-runs",run_totals(runs,long_profiles,ru));
        study=region(study,"read-limits",qwen_controls(reference,report,uncensored,ru));
        study=region(study,"stride-controls",qwen_controls(reference,report,q4,ru));
        study=region(study,"cached-runs",warm_prompts(runs,report,ru));
        study=region(study,"reloaded",reloads(reference,runs,report,ru));
        study=region(study,"long-runs",trial_table(longer_runs,ru));
        study=region(study,"held-runs",trial_table(extra_runs,ru));
        study=region(study,"mixed-runs",trial_table(mixed_runs,ru));
        study=region(study,"grade-runs",grades(reference,report,hold_profiles,ru));
        for (bool small:{false,true}) {
            const Text stem=small?"read-ahead-small":"read-ahead";
            const Text more_stem=small?"read-held-small":"read-held";
            files.image(study,more_stem+suffix,experiment_chart(extra_runs,true,ru,small));
            files.image(study,stem+suffix,experiment_chart(selected,false,ru,small));
            const Text timing=small?"api-latency-small":"api-latency";
            files.image(results,timing+suffix,response_chart(list,ru,small));
        }
        files.image(results,"deepseek-1214-small"+suffix,detail(ds,f,ru,true));
    }
    files.check(edit);
    check_links();
    for(auto& m:expanded)std::cout<<(m.id==glm54?"Archived · ":"")
        <<std::left<<std::setw(32)<<m.id<<std::right<<std::setw(7)<<fmt(m.pair.central())
        <<" tok/s · "<<fixed(m.pair.first_ms(),0)<<" ms · "<<m.pair.samples.size()<<" streams\n";
    std::cout<<"DeepSeek code "<<fmt(f.code)<<", prose "<<fmt(f.prose)<<", overall "<<fmt(ds.pair.pooled())<<", loader "<<fmt(f.before/f.after)<<"x\n";
}
}
