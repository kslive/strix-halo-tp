// SPDX-License-Identifier: MIT
#pragma once
#include "startup.hpp"
#include "../verified-edits/study.hpp"
#include "pages.hpp"
#include "../decoding-loops/chart.hpp"

namespace st::upload {
struct ApiGroup {
    std::vector<double> rates, first, end;
    size_t repeats=0;
};
inline size_t api_group(const Text& name){
    // Reporting labels only. The server sees the same requests in both runs.
    if(name.starts_with("en_"))return 1;
    if(name.starts_with("ru_"))return 2;
    require(name=="py_cache" || name=="ts_queue" || name=="go_pool" || name=="rust_csv",
            "unclassified GLM speed task");
    return 0;
}
struct ApiSide {
    std::array<ApiGroup,3> groups;
    std::vector<double> rates, first, full;
    double sum=0;
    u64 smoke=0, direct=0, thinking=0, cached=0, ubatch=0, width=0;
    Text graph, upload, tiles, exchange;
};
struct Matched {
    std::array<ApiSide,2> modes;
    u64 faster=0, matched=0, thoughts=0, checked=0, down=0, up=0, cached_changed=0;
    Words missed, recovered;
    Text quant;
    u64 context=0;
};
inline Matched matched_api(const Json& old,const Json& current){
    // Validates all 144 request hashes against the C++ request generator.
    (void)pages::glm54_api(old);
    (void)pages::glm54_api(current);
    Matched result;
    result.quant=str(current.at("quant"));
    result.context=count(current.at("context"));
    require(old.at("context")==current.at("context") && current.at("quant")==old.at("quant"),
            "GLM pair changed weights or context");
    const auto& base=old.at("settings");
    const auto& test=current.at("settings");
    for(const Text field:{"set","cache","kv","wire"}){
        require(base.at(field)==test.at(field),"GLM incompatible API setup");
    }
    require(base.at("upload")=="original" && base.at("mode")=="base" && count(base.at("draft"))==0 &&
            !base.contains("edit") && base.at("exchange")=="default" && base.at("tiles")=="off" && count(base.at("ubatch"))==128 && test.at("upload")=="paired","invalid reference pair");
    for(size_t p=0;p<2;++p){
        const auto& cfg=p?test:base;
        auto& m=result.modes.at(p);
        m.graph=str(cfg.at("mode"));
        m.tiles=str(cfg.at("tiles"));
        m.exchange=str(cfg.at("exchange"));
        if(cfg.contains("edit"))m.exchange+=" · "+str(cfg.at("edit"));
        m.upload=str(cfg.at("upload"));
        m.width=count(cfg.at("draft"));
        m.ubatch=count(cfg.at("ubatch"));
    }
    for(const Text suite:{"speed","smoke","quality"}){
        const auto& u=old.at("sets").at(suite);
        const auto& v=current.at("sets").at(suite);
        require(u.at("requests")==v.at("requests"),"different prompt order");
        for(size_t i=0;i<u.at("rows").size();++i){
            const auto& a=u.at("rows").at(i);
            const auto& b=v.at("rows").at(i);
            require(a.at(0)==b.at(0) && count(a.at(1))==count(b.at(1)),"GLM API prompt changed");
            const bool visible=a.at(6)==b.at(6);
            const bool thoughts=u.at("reason").at(i)==v.at("reason").at(i);
            result.matched+=visible;
            result.thoughts+=thoughts;
            result.cached_changed+=count(u.at("cached").at(i))!=count(v.at("cached").at(i));
            if(visible && thoughts && a.at(2)==b.at(2) && a.at(5)==b.at(5) && a.at(8)==b.at(8)){
                require(a.at(7)==b.at(7),"conflicting GLM grade");
            }
            if(suite!="speed"){
                result.checked+=visible;
                const bool before=a.at(7).get<bool>(),after=b.at(7).get<bool>();
                const Text name=str(a.at(0));
                if(before && !after){++result.down;result.missed.push_back(name);}
                if(!before && after){++result.up;result.recovered.push_back(name);}
            }
            for(size_t p=0;p<2;++p){
                const auto& row=p?b:a;
                auto& side=result.modes.at(p);
                side.cached+=count((p?v:u).at("cached").at(i));
                if(suite=="speed"){
                    const auto t=real(row.at(3)),end=real(row.at(4));
                    side.rates.push_back(319/(end-t));
                    side.first.push_back(t);
                    side.full.push_back(320/end);
                    side.sum+=end;
                    auto& group=side.groups.at(api_group(str(row.at(0))));
                    group.rates.push_back(side.rates.back());
                    group.first.push_back(t);
                    group.end.push_back(end);
                    if(i>=10){
                        const auto& forward=(p?v:u).at("rows").at(19-i);
                        require(forward.at(0)==row.at(0),"speed suite is not mirrored");
                        group.repeats+=forward.at(6)==row.at(6);
                    }
                }else if(row.at(7).get<bool>()){
                    if(suite=="smoke")++side.smoke;
                    else if(i<24)++side.direct;
                    else ++side.thinking;
                }
            }
            if(suite=="speed")result.faster+=result.modes[1].rates.back()>result.modes[0].rates.back();
        }
    }
    for(const auto& mode:result.modes){
        for(size_t k=0;k<3;++k){
            const auto& g=mode.groups.at(k);
            const size_t expected=k==2?4:8;
            require(g.rates.size()==expected && g.first.size()==expected && g.end.size()==expected &&
                    g.repeats<=expected/2,"GLM breakdown size");
        }
    }
    return result;
}
// Exclude warmups, ungraded completions, tuning runs and replays.
// Each exercise in the checked API and three matched diagnostic suites
// contributes one vote, regardless of its number of turns.
struct Score {
    u64 total=0, before=0, after=0, lost=0, gained=0;
};
inline Score paired_score(const Matched& data,const std::vector<cycle::Strip>& suites){
    auto passed=[](const ApiSide& s){
        require(s.smoke<=4 && s.direct<=24 && s.thinking<=24,"invalid GLM API score");
        return s.smoke+s.direct+s.thinking;
    };
    Score result{52,passed(data.modes.at(0)),passed(data.modes.at(1)),data.down,data.up};
    require(result.lost<=result.before && result.gained<=52-result.before &&
            result.before-result.lost+result.gained==result.after,"GLM API scores disagree");
    const auto model="GLM-5.4 "+data.quant;
    std::set<Text> seen;
    for(const auto& item:suites){
        if(item.model!=model || item.suite=="loopmini" || (item.seconds[0]==0 && item.seconds[1]==0))continue;
        const size_t n=item.exercises.size();
        const auto id=item.suite;
        require(seen.insert(id).second && ((id=="loops" && n==21) || (id=="loopcode" && n==6) ||
                    (id=="loopcarry" && n==12)),"unexpected paired GLM series");
        require(item.seconds[0]>0 && item.seconds[1]>0,"missing time in paired GLM exercise");
        const auto a=item.count[0], b=item.trial[0], lost=item.lost;
        require(a<=n && b<=n && lost<=a && a-lost<=b && b+lost<=n,"impossible GLM overlap");
        result.before+=a;
        result.after+=b;
        result.lost+=lost;
        result.gained+=b-(a-lost);
        result.total+=n;
    }
    require(result.before+result.gained==result.after+result.lost,"inconsistent GLM result");
    return result;
}
inline Text intro(const Matched& data,const std::vector<cycle::Strip>& suites,
                  const std::vector<edits::Run>& runs,bool ru){
    const auto score=paired_score(data,suites);
    auto tr=[ru](View en,View local){return Text(ru?local:en);};
    auto n=[ru](double f){return number(f,2,ru);};
    const auto& base=data.modes.at(0);
    const auto& opt=data.modes.at(1);
    auto module=[&](View mode)->const edits::EditRow&{
        const edits::EditRow* found=nullptr;
        for(const auto& run:runs){
            if(run.mode!=mode)continue;
            for(const auto& row:run.rows)if(row.task=="G_module"){
                require(!found && row.passed && row.exact && row.unchanged && row.n>1 &&
                        row.first<row.last && row.last<=row.wall,"unmatched GLM edit");
                found=&row;
            }
        }
        require(found!=nullptr,"missing GLM edit");
        return *found;
    };
    const auto& original=module("original");
    const auto& edit=module("sampled");
    require(edit.n==original.n && edit.hit>0 && edit.hit<=edit.n,"bad GLM edit coverage");
    auto link=tr("README.md","README.ru.md");
    std::ostringstream s;
    s<<"**GLM-5.4 · "<<data.quant<<"**. "
     <<tr("Both runs used the same weights on the same pair of GPUs. ",
           "Оба запуска прошли на одной паре GPU с одинаковыми весами. ")
     <<tr("Medians across 20 answers of 320 tokens each were **","Медиана по 20 ответам длиной 320 токенов — **")
     <<n(median(base.rates))<<" → "<<n(median(opt.rates))
     <<tr(" tok/s** after the first token and **"," ток/с** после первого токена и **")
     <<n(median(base.full))<<" → "<<n(median(opt.full))
     <<tr(" tok/s** including the prompt."," ток/с** с учётом чтения запроса.")
     <<"\n\n"<<tr("**New code** · Median across eight replies after the first token was ",
                     "**Новый код** · Медиана по восьми ответам после первого токена составила ")
     <<n(median(base.groups.at(0).rates))<<" → **"<<n(median(opt.groups.at(0).rates))<<tr(" tok/s**."," ток/с**.")
     <<"\n\n"<<tr("**One repeated C++ edit** · ","**Повторяющаяся правка C++** · ")
     <<n(original.rate())<<" → **"<<n(edit.rate())
     <<tr(" tok/s** after the first token. The model verified "," ток/с** после первого токена. Модель подтвердила ")
     <<edit.hit<<tr(" of "," из ")<<edit.n
     <<tr(" output tokens from the input. The full request took "," токенов ответа по исходнику. Весь запрос занял ")
     <<n(static_cast<double>(edit.wall)/1e6)
     <<tr(" s. [C++ patch]"," с. [Патч C++]")<<"(experiments/verified-edits/sampled.patch) · ["
     <<tr("All edits","Все правки")<<"](experiments/verified-edits/"<<link<<")"
     <<"\n\n"<<tr("Graded exercises","Задачи с эталоном")<<" · **"<<score.before<<"/"<<score.total
     <<" → "<<score.after<<"/"<<score.total<<"**. "
     <<tr("The new build fixed ","Число исправленных ошибок — ")<<score.gained
     <<tr(score.gained==1?" error and introduced ":" errors and introduced ",", новых — ")<<score.lost<<". ";
    if(score.lost)s<<tr("This profile is experimental. ","Профиль экспериментальный. ");
    s<<"["<<tr("API comparison","Сравнение API")<<"](experiments/paired-upload/"<<link<<")";
    if(score.total>52)s<<" · ["<<tr("Code, dialogue and history","Код, диалоги и история")
                         <<"](experiments/decoding-loops/"<<link<<")";
    return s.str();
}
inline Text compare_api_table(const Matched& row,bool ru){
    std::ostringstream s;
    auto n=[&](double v){return number(v,2,ru);};
    auto labels=[&](const Words& tasks){
        Text line;
        for(auto& task:tasks){
            if(!line.empty())line+=", ";
            line+="\x60"+task+"\x60";
        }
        return line.empty()?Text("—"):line;
    };
    s<<"**"<<row.quant<<" · "<<row.context<<(ru?" токенов**\n\n":" tokens**\n\n")
     <<(ru?"| Загрузка · режим · блоки · обмен · правки | Микробатч | Черновик | API, ток/с | Первый токен, с | 20 ответов, с |\n":
            "| Upload · mode · tiles · exchange · edits | Microbatch | Draft | API tok/s | First token, s | 20 answers, s |\n")
     <<"|:--|--:|--:|--:|--:|--:|\n";
    for(const auto& m:row.modes){
        s<<"| "<<m.upload<<" · "<<m.graph<<" · "<<m.tiles<<" · "<<m.exchange<<" | "<<m.ubatch<<" | "<<m.width<<" | "<<n(median(m.rates))
         <<" | "<<n(median(m.first))<<" | "<<n(m.sum)<<" |\n";
    }
    const auto& a=row.modes[0];
    const auto& b=row.modes[1];
    const auto gain=100*(median(b.rates)/median(a.rates)-1);
    s<<"\n"<<(ru?"Изменение медианы генерации **":"Median decode change **")
     <<(gain>=0?"+":"")<<n(gain)<<"%**. "<<(ru?"Быстрее в ":"Faster in ")<<row.faster
     <<(ru?" из 20 сравнений. ":" of 20 comparisons. ")
     <<(ru?"Совпало содержимое ответов с учётом вызовов инструментов в ":"Matching output including tool calls in ")
     <<row.matched<<"/72"<<(ru?", среди оцениваемых заданий в ":", on graded cases in ")<<row.checked<<"/52. "
     <<(ru?"Хеш рассуждений совпал в ":"Reasoning hashes matched in ")<<row.thoughts
     <<(ru?"/72, включая пустые рассуждения.\n\n":"/72, including empty traces.\n\n")
     <<(ru?"| Загрузка | Формат и инструменты | Обычный запрос | Запрошено рассуждение | Токенов из кэша |\n":
           "| Upload | Format and tools | Direct | Thinking | Cached tokens |\n")
     <<"|:--|--:|--:|--:|--:|\n";
    for(const auto& m:row.modes){
        s<<"| "<<m.upload<<" | "<<m.smoke<<"/4 | "<<m.direct<<"/24 | "<<m.thinking<<"/24 | "<<m.cached<<" |\n";
    }
    s<<"\n"<<(ru?"Успехи, перешедшие в ошибки (":"Passes lost (")<<row.down<<") · "<<labels(row.missed)
     <<"\n\n"<<(ru?"Исправленные ошибки (":"New passes (")<<row.up<<") · "<<labels(row.recovered)
     <<"\n\n"<<(ru?"Число токенов из кэша отличалось в ":"Cached token counts differed in ")
     <<row.cached_changed<<(ru?" из 72 пар.":" of 72 pairs.");
    s<<"\n\n"<<(ru?"**Новый код и текст**":"**New code and prose**")<<"\n\n"
     <<(ru?"| Задачи | Ответов | До, ток/с | После, ток/с | Мин–макс после | Первый токен, с | До конца, с | Совпало при повторе |\n":
            "| Workload | Answers | Before, tok/s | After, tok/s | After min–max | First token, s | Last token, s | Repeat matches |\n")
     <<"|:--|--:|--:|--:|--:|--:|--:|--:|\n";
    const Words names=ru?Words{"Новый код","Английский текст","Русский текст"}:
                         Words{"New code","English prose","Russian prose"};
    for(size_t k=0;k<names.size();++k){
        const auto& g=b.groups.at(k);
        const auto span=std::minmax_element(g.rates.begin(),g.rates.end());
        require(span.first!=g.rates.end(),"missing paired speed data");
        s<<"| "<<names.at(k)<<" | "<<g.rates.size()<<" | "<<n(median(a.groups.at(k).rates))<<" | "<<n(median(g.rates))
         <<" | "<<n(*span.first)<<"–"<<n(*span.second)<<" | "<<n(median(g.first))<<" | "<<n(median(g.end))
         <<" | "<<g.repeats<<"/"<<g.rates.size()/2<<" |\n";
    }
    s<<(ru?"\nСкорости и времена даны по медиане. Два столбца времени относятся к ускоренному режиму и отсчитываются от начала запроса. Для последнего столбца сверяем хеши двух ответов ускоренной модели на каждый запрос. В задачах на новый код используются Python, TypeScript, Go и Rust. Правки готовых файлов измеряются отдельно.":
           "\nRates and times are medians. Both times use the optimized run and start at the request. Repeat matches count prompts with identical output hashes in the two passes of the optimized run. New code covers Python, TypeScript, Go and Rust. File edits have a separate benchmark.");
    return s.str();
}
}
