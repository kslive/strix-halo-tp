// SPDX-License-Identifier: MIT
#include "scoreboard.hpp"

namespace st::pages {
namespace {
constexpr View ink="#f6f7ff", dim="#c3cbe1", ember="#ff975f", cyan="#4aebdb", purple="#b4a5ff";
struct Rate {
    std::optional<double> a;
    double b;
    std::optional<double> change()const {
        if(!a)return {};
        return 100*(b/ *a-1);
    }
};
Rate rates(const Scoreboard::Row& r,bool software){
    if(software)return {r.engine.base.rate(),r.engine.patch.rate()};
    return {r.single,r.pair};
}
// Time savings use sums across all replies. They include failed tasks.
void merge_time(drafts::Pair& combined,const drafts::Pair& p){
    combined.n+=p.n;
    combined.ok+=p.ok;
    combined.base.seconds+=p.base.seconds;
    combined.patch.seconds+=p.patch.seconds;
}
Text percent(double delta,bool ru){
    return (delta>=0?"+":"")+fmt(delta,ru)+"%";
}
Text duration(double seconds,bool ru,bool compact=false){
    const auto t=std::lround(seconds);
    const auto minutes=std::to_string(t/60), secs=std::to_string(t%60);
    if(compact)return minutes+":"+(t%60<10?"0":"")+secs;
    return minutes+Text(tr(ru," min "," мин "))+(t%60<10?"0":"")+secs+Text(tr(ru," s"," с"));
}
struct Canvas {
    std::ostringstream s;
    void text(int x,int y,int size,View value,View fill=ink,View anchor="start",
              int weight=600,bool mono=false) {
        s<<"<text x=\""<<x<<"\" y=\""<<y<<"\" fill=\""<<fill<<"\" text-anchor=\""<<anchor
         <<"\" font-size=\""<<size<<"\" font-weight=\""<<weight<<"\"";
        if(mono)s<<" font-family=\"ui-monospace,Menlo,Consolas,monospace\"";
        s<<">"<<escape_xml(value)<<"</text>\n";
    }
    void box(int x,int y,int w,int h,View fill,int r=0){
        s<<"<rect x=\""<<x<<"\" y=\""<<y<<"\" width=\""<<w<<"\" height=\""<<h<<"\" rx=\""
         <<r<<"\" fill=\""<<fill<<"\"/>\n";
    }
    void line(int x,int y,int end,int stop,View color){
        s<<"<path d=\"M"<<x<<" "<<y<<"L"<<end<<" "<<stop<<"\" stroke=\""<<color<<"\"/>\n";
    }
    Canvas(int w,int h,bool phone,View title,View desc) {
        s<<"<svg xmlns=\"http://www.w3.org/2000/svg\" width=\""<<w<<"\" height=\""<<h
         <<"\" viewBox=\"0 0 "<<w<<" "<<h<<"\" role=\"img\" aria-labelledby=\"t d\">\n"
         <<"<title id=\"t\">"<<escape_xml(title)<<"</title><desc id=\"d\">"<<escape_xml(desc)<<"</desc>\n";
        s<<R"svg(<defs>
<linearGradient id="base" x2="1" y2="1"><stop stop-color="#0e101d"/><stop offset="1" stop-color="#17192e"/></linearGradient>
<linearGradient id="warm"><stop stop-color="#ff9c5e"/><stop offset="1" stop-color="#f55048"/></linearGradient>
<linearGradient id="cool"><stop stop-color="#26bdbb"/><stop offset="1" stop-color="#4ef4dc"/></linearGradient>
<linearGradient id="shade"><stop stop-color="#3b285e" stop-opacity="0"/><stop offset="1" stop-color="#8374d9" stop-opacity=".17"/></linearGradient>
<pattern id="grid" width="72" height="36" patternUnits="userSpaceOnUse"><path d="M0 18 36 0 72 18 36 36Z" fill="none" stroke="#b5acff" stroke-width=".8" opacity=".17"/></pattern>
</defs>
)svg";
        box(0,0,w,h,"url(#base)",26);
        const int corner=phone?352:735;
        s<<"<path d=\"M"<<corner<<" 0H"<<w-26<<"Q"<<w<<" 0 "<<w<<" 26V154H"<<corner
         <<"Z\" fill=\"url(#shade)\"/>\n";
        s<<"<path d=\"M"<<corner<<" 0H"<<w-26<<"Q"<<w<<" 0 "<<w<<" 26V145H"<<corner+126
         <<"Z\" fill=\"url(#grid)\"/>\n";
        s<<"<g font-family=\"Inter,Arial,Helvetica,sans-serif\" style=\"font-variant-numeric:tabular-nums\">\n";
        // Paired traces echo the orange and turquoise USB4 links in the cover.
        s<<"<g transform=\"translate("<<w-188<<" 12)\" fill=\"none\" stroke-width=\"4\" stroke-linecap=\"round\">\n"
         <<R"svg(<path d="M4 20 57 47Q66 52 76 47L143 13" stroke="url(#warm)"/>
<path d="M4 33 57 60Q66 65 76 60L143 26" stroke="url(#cool)"/>
<path d="M4 46 57 73Q66 78 76 73L143 39" stroke="#a795fd"/>
</g>
)svg";
    }
    Text finish(){return s.str()+"</g>\n</svg>\n";}
};
} // namespace

Scoreboard::Scoreboard(const List& active,const drafts::List& matched){
    require(!active.empty()&&active.size()==matched.size(),"incomplete comparison roster");
    std::set<Text> seen;
    for(const auto& item:active){
        const auto it=std::find_if(matched.begin(),matched.end(),[&](const auto& test){
            return test.model==item.name;
        });
        require(it!=matched.end() && seen.insert(it->model).second,"missing or duplicate matched study");
        const auto& group=it->at("all");
        require(group.n==56 && group.ok<=group.n && group.base.tokens==group.patch.tokens &&
                group.base.seconds>0 && group.patch.seconds>0 && group.base.rate()>0 && group.patch.rate()>0,
                "invalid paired measurements");
        const auto api=item.pair.central();
        require(api>0 && (!item.single || *item.single>0),"invalid stream rate");
        rows.push_back({Text(item.name),Text(item.id),it->id,item.single,api,group});
        singles+=item.single.has_value();
        merge_time(total,group);
        drafts::Pair classified;
        for(const auto key:{"open","tools","data","long","checks"}){
            const auto& subset=it->at(key);
            require(subset.n && subset.ok<=subset.n && subset.base.seconds>0 &&
                    subset.patch.seconds>0,"invalid request class");
            merge_time(classified,subset);
            merge_time(tasks[key],subset);
        }
        require(classified.n==group.n && classified.ok==group.ok &&
                std::abs(classified.base.seconds-group.base.seconds)<1.e-6 &&
                std::abs(classified.patch.seconds-group.patch.seconds)<1.e-6,
                "request classes must cover the whole comparison");
    }
    require(singles>0,"no single-station references");
}

Text Scoreboard::takeaway(bool software,bool ru) const{
    std::ostringstream s;
    if(software){
        const auto count=std::to_string(total.n);
        const auto correct=std::to_string(total.ok);
        auto elapsed=duration(total.base.seconds,ru)+" → "+duration(total.patch.seconds,ru);
        s<<"**"<<elapsed<<tr(ru," across "," на ")<<count
         <<tr(ru," requests per build"," запросов в каждой версии")<<"** ("
         <<percent(-total.saved(),ru)<<"). "
         <<tr(ru,"All ","Совпали все ")<<count
         <<tr(ru," output pairs matched. Both builds passed "," пар ответов. Обе сборки прошли ")
         <<correct<<tr(ru," checks."," проверок.");
    } else {
        const auto best=std::max_element(rows.begin(),rows.end(),[](const auto& a,const auto& b){
            return rates(a,false).change()<rates(b,false).change();
        });
        s<<tr(ru,"Largest relative gain · ","Наибольший прирост · ")
         <<"**"<<best->name<<"** "<<fmt(*best->single,ru)<<" → **"<<fmt(best->pair,ru)
         <<tr(ru," tok/s"," ток/с")<<"** ("<<percent(*rates(*best,false).change(),ru)<<").";
    }
    return s.str();
}

Text Scoreboard::contrast(bool ru)const{
    const auto value=[&](const Text& key){
        return "**"+percent(-tasks.at(key).saved(),ru)+"**";
    };
    return Text(tr(ru,"Total time by task · Tool calls ","Полное время по задачам · Вызовы инструментов "))+value("tools")+
        Text(tr(ru,", data and edits ",", обработка данных и правки "))+value("data")+
        Text(tr(ru,", free-form text and code ",", свободная генерация текста и кода "))+value("open")+".";
}

Text Scoreboard::by_task(bool ru)const{
    std::ostringstream s;
    s<<tr(ru,"| Workload | Pairs | Passed per build | Before, s | After, s | Time change |",
             "| Задания | Пар | Пройдено в каждой сборке | До, с | После, с | Изменение времени |")
     <<"\n| :-- | --: | --: | --: | --: | --: |\n";
    auto row=[&](View name,const drafts::Pair& p){
        s<<"| "<<name<<" | "<<p.n<<" | "<<p.ok<<" | "<<fmt(p.base.seconds,ru)
         <<" | "<<fmt(p.patch.seconds,ru)<<" | "<<percent(-p.saved(),ru)<<" |\n";
    };
    row(tr(ru,"Text and code","Текст и код"),tasks.at("open"));
    row(tr(ru,"Tool calls","Вызовы инструментов"),tasks.at("tools"));
    row(tr(ru,"Data and edits","Данные и правки"),tasks.at("data"));
    row(tr(ru,"Long inputs","Длинные запросы"),tasks.at("long"));
    row(tr(ru,"Short checks","Короткие проверки"),tasks.at("checks"));
    row(tr(ru,"**All**","**Все задания**"),total);
    return s.str();
}

Text Scoreboard::patches(bool ru)const{
    const auto manifest=json(root()/"experiments/verified-drafts/profiles.json");
    std::ostringstream s,links;
    s<<tr(ru,"| Model | Profile | 56 requests, s | Time saved |",
             "| Модель | Профиль | 56 запросов, с | Экономия |")
     <<"\n| :-- | :-- | --: | --: |\n";
    std::set<Text> seen;
    for(const auto& item:rows){
        const auto evidence="experiments/engine-pairs/results/"+item.study+".json";
        const auto data=json(root()/evidence);
        const auto alias=str(data.at("alias"));
        require(data.at("model")==item.name && seen.insert(alias).second,"wrong patch profile");
        const auto id=str(manifest.at("aliases").at(alias));
        const auto& group=item.engine;
        s<<"| ["<<item.name<<"](models/"<<item.id<<"/) | `"<<alias<<"` | ["
         <<fmt(group.base.seconds,ru)<<" → "<<fmt(group.patch.seconds,ru)<<"]("<<evidence<<") | "
         <<fmt(group.saved(),ru)<<"% |\n";
        links<<"\n<details>\n<summary>"<<escape_xml(item.name)<<" · "<<escape_xml(alias)<<"</summary>\n\n";
        size_t n=0;
        for(const auto& source:manifest.at("profiles").at(id)){
            bool measured=false;
            for(const auto& change:source.at("steps")){
                const auto file=str(change.at("file"));
                if(!file.ends_with(".patch"))continue;
                // The baseline already contains the earlier preparation steps in each source tree.
                if(file.starts_with("experiments/verified-drafts/"))measured=true;
                if(!measured)continue;
                require(relative_name(file) && file.starts_with("experiments/") &&
                        manifest.at("files").contains(file) && fs::is_regular_file(root()/file),
                        "missing measured patch");
                links<<++n<<". ["<<file.substr(12)<<"]("<<file<<")\n";
            }
        }
        require(n,"no patch steps for "+alias);
        links<<"\n["<<tr(ru,"All 56 pairs","Все 56 пар")<<"]("<<evidence<<") · ["
             <<tr(ru,"Source preparation","Подготовка исходников")
             <<"](experiments/verified-drafts/"
             <<tr(ru,"README.md#prepare-the-accelerated-engines","README.ru.md#подготовка-ускоренных-движков")
             <<")\n\n</details>\n";
    }
    require(seen.size()==manifest.at("aliases").size(),"incomplete alias index");
    s<<"\n"<<tr(ru,"Open a model for the patches applied in the comparison. The profile also prepares dependencies and copies headers.",
        "Раскройте модель, чтобы увидеть патчи в порядке применения. Профиль также готовит зависимости и копирует заголовочные файлы.")<<"\n";
    return s.str()+links.str();
}

Text Scoreboard::chart(bool software,bool ru,bool phone)const{
    const auto t=[&](View en,View local){return tr(ru,en,local);};
    const auto title=software?t("C++ & HIP patches","Патчи C++ и HIP"):t("One station vs two","Одна станция → две");
    const auto desc=software?t("Same GPUs and weights. Total tokens divided by engine decode time. Each build ran 56 requests per model.",
                                   "Те же GPU и веса. Число токенов делится на время генерации. По 56 запросов на модель для каждой сборки."):
                             t("API median in tokens per second. One answer at a time, 320 tokens per answer. A dash marks an unavailable baseline.",
                               "Медиана API в токенах в секунду. Один ответ за раз, по 320 токенов. Прочерк означает отсутствие замера.");
    const int w=phone?640:1280, pad=phone?28:44;
    const int step=phone?119:78, top=phone?215:210;
    const int bottom=top+step*static_cast<int>(rows.size()),h=bottom+(phone?104:76);
    const int left=phone?pad:385, plot=phone?317:398;
    const int right=w-pad, a=phone?465:925, b=phone?right:1070;
    const auto units=t("tok/s","ток/с");
    auto high=0.;
    for(const auto& item:rows){
        auto v=rates(item,software);
        high=std::max({high,v.b,v.a.value_or(0.)});
    }
    const int limit=int(std::ceil(high/20))*20;
    Canvas c(w,h,phone,title,desc);
    c.box(pad,28,13,13,ember,3);c.box(pad+20,28,13,13,cyan,3);
    c.text(pad+49,42,phone?21:19,software?"02  /  STRIX HALO   +   HIP":"01  /  STRIX HALO   +   USB4",dim,"start",700,true);
    c.text(pad,phone?106:105,phone?44:54,title,ink,"start",750);
    const auto caption=software?t("Same pair  /  56 requests per model","Та же пара  /  56 запросов на модель"):
                                t("API median  /  320 tokens per reply","Медиана API  /  320 токенов на ответ");
    c.text(pad,phone?145:146,phone?25:26,caption,dim,"start",500);
    const auto first=software?t("Before","До"):t("Single","Одна");
    const auto after=software?t("After","После"):t("Pair","Две");
    if(!phone){
        c.text(right,140,21,software?t("ENGINE  /  TOKENS PER SECOND","ДВИЖОК  /  ТОКЕНОВ В СЕКУНДУ"):
                                      t("API  /  TOKENS PER SECOND","API  /  ТОКЕНОВ В СЕКУНДУ"),dim,"end",600,true);
        c.text(pad,top-18,21,t("Model","Модель"),dim);
        c.text(a,top-18,22,first,ember,"end");
        c.text(b,top-18,22,after,cyan,"end");
        c.text(right,top-18,22,t("Gain","Прирост"),purple,"end");
        for(int i=0;i<3;++i)c.text(left+i*plot/2,top-18,18,std::to_string(limit*i/2),dim,i==0?"start":i==1?"middle":"end",500,true);
    }else{
        c.box(pad,177,25,9,ember,4);
        c.text(pad+37,191,25,first,ember);
        c.box(pad+154,177,25,9,cyan,4);
        c.text(pad+191,191,25,after,cyan);
        c.text(right,191,24,units,dim,"end",600,true);
    }
    const auto width=[&](double value){return int(std::lround(plot*value/limit));};
    int y=top;
    for(const auto& item:rows){
        const auto r=rates(item,software);
        const auto d=r.change();
        c.line(pad,y,right,y,"#363951");
        c.text(pad,y+(phone?39:47),phone?28:24,item.name,ink,"start",660);
        const int mid=y+(phone?78:39);
        if(!phone){
            for(int j=0;j<=4;++j)c.line(left+plot*j/4,y+1,left+plot*j/4,y+step-1,"#30334b");
        }
        c.box(left,mid-15,plot,10,"#292e45",5);
        c.box(left,mid+4,plot,12,"#292e45",6);
        if(r.a)c.box(left,mid-15,width(*r.a),10,"url(#warm)",5);
        c.box(left,mid+4,width(r.b),12,"url(#cool)",6);
        const int numberY=mid+(phone?10:9);
        c.text(a,numberY,phone?28:26,r.a?fmt(*r.a,ru):"—",r.a?ember:dim,"end",700,true);
        c.text(b,numberY,phone?28:26,fmt(r.b,ru),cyan,"end",700,true);
        c.text(right,y+(phone?39:48),phone?27:24,d?percent(*d,ru):"—",d?purple:dim,"end",700,true);
        y+=step;
    }
    c.line(pad,bottom,right,bottom,"#474a65");
    if(software){
        c.text(pad,bottom+(phone?39:46),phone?24:22,t("All replies, including errors  /  mm:ss","Все ответы, включая ошибки  /  мин:с"),dim);
        c.text(right,bottom+(phone?78:46),phone?25:23,
            duration(total.base.seconds,ru,true)+" → "+duration(total.patch.seconds,ru,true)+"  /  "+percent(-total.saved(),ru)+
            Text(t(" time"," времени")),cyan,"end",700,true);
    }else{
        c.text(pad,bottom+(phone?39:46),phone?24:22,t("Earlier single-host runs","Одна станция по ранним замерам"),dim);
        c.text(right,bottom+(phone?78:46),phone?24:22,t("—  No single-host result","—  Нет одиночного замера"),dim,"end");
    }
    return c.finish();
}
}  // namespace st::pages
