#include "pages.hpp"
namespace st::pages {
namespace {
constexpr View paper="#f4f7ff",grey="#b4c1d9",mint="#53e3d3",lilac="#bca7ff",orange="#ff9b67";
struct Svg{
    std::ostringstream s;
    Svg(int w,int h,View title,View desc){
        s<<"<svg xmlns=\"http://www.w3.org/2000/svg\" width=\""<<w<<"\" height=\""<<h<<"\" viewBox=\"0 0 "<<w<<" "<<h
         <<"\" role=\"img\" aria-labelledby=\"title description\">\n<title id=\"title\">"<<escape_xml(title)
         <<"</title><desc id=\"description\">"<<escape_xml(desc)<<"</desc>\n<rect width=\""<<w<<"\" height=\""<<h
         <<"\" rx=\"22\" fill=\"#101426\"/>\n<g font-family=\"Inter, Arial, Helvetica, sans-serif\">\n";
    }
    void rect(int x,int y,int w,int h,int r,View fill){
        s<<"<rect x=\""<<x<<"\" y=\""<<y<<"\" width=\""<<w<<"\" height=\""<<h<<"\" rx=\""<<r<<"\" fill=\""<<fill<<"\"/>\n";
    }
    void text(int x,int y,int size,View color,bool end,View label){
        s<<"<text x=\""<<x<<"\" y=\""<<y<<"\" text-anchor=\""<<(end?"end":"start")<<"\" font-size=\""<<size
         <<"\" font-weight=\""<<(size>=23?700:500)<<"\" fill=\""<<color<<"\">"<<escape_xml(label)<<"</text>\n";
    }
    Text finish(){return s.str()+"</g>\n</svg>\n";}
};
Text compact(const List& list,bool ru){
    Svg svg(560,893,tr(ru,"Pair speeds","Скорость пары"),
        tr(ru,"Median output tokens per second on one station and on two.",
              "Медиана в токенах за секунду на одной станции и на двух."));
    svg.text(24,43,27,paper,false,tr(ru,"Decode speed","Скорость генерации"));
    svg.text(534,43,21,mint,true,tr(ru,"Pair, tok/s","Пара, ток/с"));
    svg.text(24,76,20,grey,false,tr(ru,"API median  ·  320 tokens per answer","Медиана API  ·  320 токенов в ответе"));
    double max_rate=0,best=0;
    for(const auto& m:list){
        max_rate=std::max({max_rate,m.pair.central(),m.single.value_or(0)});
        best=std::max(best,m.gain().value_or(0));
    }
    require(max_rate>0,"invalid scale");
    auto w=[=](double x){return std::lround(510*x/max_rate);};
    int y=126;
    for(const auto& m:list){
        const auto color=m.id==deep?lilac:mint;
        if(m.id==deep)svg.rect(13,y-31,534,90,9,"#27213f");
        svg.text(24,y,24,m.id==deep?color:paper,false,m.name);
        svg.text(534,y,25,color,true,fmt(m.pair.central(),ru));
        svg.rect(25,y+12,510,9,4,"#29334d");svg.rect(25,y+12,w(m.pair.central()),9,4,color);
        if(m.single)svg.rect(25,y+24,w(*m.single),4,2,"#8e9dc1");
        const auto one=Text(tr(ru,"Single  ","Одна станция  "))+(m.single?fmt(*m.single,ru):"—");
        svg.text(24,y+51,19,grey,false,one);
        svg.text(534,y+51,20,!m.single?grey:m.gain()==best?orange:paper,true,gain(m,ru));
        y+=94;
    }
    svg.text(24,870,18,grey,false,tr(ru,"—   No matched single-station measurement","—   Нет сопоставимого замера на одной станции"));
    return svg.finish();
}
}
Text grades(const List& list,const Json& report,const Json& picks,bool ru) {
    std::ostringstream s;
    s<<tr(ru,"| Model | Profile | Smoke / 4 | Direct / 24 | Thinking / 24 | Same verdict | Matched output |",
             "| Модель | Профиль | Базовые / 4 | Без рассуждения / 24 | С рассуждением / 24 | Те же оценки | Те же ответы |")
     <<"\n| :-- | :-- | --: | --: | --: | --: | --: |\n";
    size_t found=0;
    for(const auto& model:list){
        if(!picks.contains(model.id))continue;
        const auto choice=str(picks.at(model.id));
        s<<"| "<<model.name<<" | `"<<choice<<"`";
        u64 same=0,matched=0;
        for(auto kind:{"smoke","quality"}){
            size_t seen=0;
            const bool quick=View(kind)=="smoke";
            for(const auto& row:report.at("comparisons")){
                if(str(row.at("model"))!=model.id||str(row.at("stage"))!="verify"||
                   str(row.at("suite"))!=kind||str(row.at("from"))!="base"||
                   str(row.at("to"))!=choice)continue;
                const auto n=count(row.at("n"));
                require(n==(quick?4U:48U)&&count(row.at("same_verdict"))<=n&&count(row.at("matched"))<=n,
                        "unexpected number of checks");
                same+=count(row.at("same_verdict"));
                matched+=count(row.at("matched"));
                for(size_t j=0;j<(quick?1U:2U);++j){
                    s<<" | "<<count(row.at("control").at("passed").at(j))<<" → "
                            <<count(row.at("candidate").at("passed").at(j));
                }
                ++seen;
            }
            require(seen==1,"missing or duplicate check comparison");
        }
        s<<" | "<<same<<"/52 | "<<matched<<"/52 |\n";
        ++found;
    }
    require(found>0&&found==picks.size(),"missing model checks");
    return s.str();
}
Trials trials(const List& list,const Json& report,const Json& picks,View suite,View stage,View baseline){
    require(one_of(suite,{"short","long","holdout"}),"unknown comparison set");
    const bool held=suite=="holdout";
    require(one_of(stage,{"sweep","repeat","verify","combine"}),"unknown comparison stage");
    require(stage!="combine"||suite=="short","combined settings use paired short runs");
    const bool single=stage=="sweep";
    require(!single||suite=="short","only short sweeps supported");
    // Use the same selection for every language, table and screen width.
    Trials samples;
    require(picks.is_object()&&!picks.empty(),"select a profile for each trial");
    for(const auto& model:list){
        if(!picks.contains(model.id))continue;
        const auto choice=str(picks.at(model.id));
        const auto questions=held?12U:10U;
        size_t found=0;
        for(const auto& row:report.at("comparisons")){
            if(str(row.at("model"))!=model.id||str(row.at("stage"))!=stage||
               str(row.at("suite"))!=suite||str(row.at("from"))!=baseline||
               str(row.at("to"))!=choice)continue;
            const auto n=count(row.at("n"));
            if(held&&n==questions)continue; // Single-order diagnostic, not the combined run.
            const auto wins=count(row.at("wins")),matched=count(row.at("matched"));
            require(n==(single?questions:2*questions)&&count(row.at("prompts"))==questions&&
                    wins<=n&&matched<=n,"trial size");
            const auto& bounds=row.at("omit_one_prompt_pct");
            Trial p{Text(model.name),choice,real(row.at("control").at("pooled")),
                real(row.at("candidate").at("pooled")),real(row.at("delta_pct")),
                real(bounds.at(0)),real(bounds.at(1)),n,wins,matched};
            require(p.a>0&&p.b>0&&p.lo<=p.hi&&std::abs(p.d-100*(p.b/p.a-1))<.001,"trial numbers");
            samples.push_back(std::move(p));++found;
        }
        require(found==1,"missing or ambiguous trial comparison");
    }
    require(samples.size()==picks.size()&&samples.size()<=7,"unknown model in trial chart");
    std::stable_sort(samples.begin(),samples.end(),[](const auto& a,const auto& b){return a.d>b.d;});
    return samples;
}
Text trial_table(const Trials& samples,bool ru,bool match_chart){
    std::ostringstream s;
    s<<tr(ru,"| Model | Profile | Before, tok/s | After, tok/s | Change | Faster | Matched |",
             "| Модель | Профиль | Было, ток/с | Стало, ток/с | Разница | Быстрее | Совпало |")
     <<"\n| :-- | :-- | --: | --: | --: | --: | --: |\n";
    auto rate=[ru,match_chart](double x){
        if(match_chart)return fmt(x,ru);
        auto t=fixed(x,3);
        if(ru)std::replace(t.begin(),t.end(),'.',',');
        return t;
    };
    for(const auto& p:samples){
        s<<"| "<<p.name<<" | `"<<p.profile<<"` | "<<rate(p.a)<<" | "<<rate(p.b)
         <<" | "<<(p.d>=0?"+":"")<<fmt(p.d,ru)<<"% | "<<p.wins<<"/"<<p.total
         <<" | "<<p.matched<<"/"<<p.total<<" |\n";
    }
    return s.str();
}
Text experiment_chart(const Trials& samples,bool held,bool ru,bool narrow){
    require(!samples.empty(),"empty experiment");
    double left=0,right=0;
    for(const auto& p:samples) {
        left=std::min({left,p.d,p.lo});
        right=std::max({right,p.d,p.hi});
    }
    left=std::floor(left);
    right=std::max(left+1,std::ceil(right));
    const int width=narrow?560:1120;
    const int first=narrow?146:174,step=narrow?112:67;
    const int last=first+static_cast<int>(samples.size())*step;
    const auto heading=narrow?tr(ru,"Two hosts · before and after","Две станции · до и после"):
                              tr(ru,"Two hosts before and after tuning","Две станции до и после настройки");
    const auto workload=held?tr(ru,"12 new prompts","12 других задач"):
                             tr(ru,"320 tokens per answer","320 токенов на ответ");
    const auto units=Text(workload)+Text(tr(ru,"  ·  pooled tok/s","  ·  ток/с"));
    Svg s(width,last+(narrow?75:61),heading,
          tr(ru,"Both profiles use two GPUs. Rates use total decode time. Markers show the range after omitting one prompt at a time.",
                "В обоих тестах работают два GPU. Скорость считаем по общему времени генерации. Отрезок показывает разброс без одной задачи."));
    s.text(30,48,narrow?30:34,paper,false,heading);
    const int start=narrow?34:583,stop=narrow?389:811;
    auto x=[&](double v){return start+int(std::lround((v-left)*(stop-start)/(right-left)));};
    if(narrow){
        s.text(30,88,21,grey,false,units);
        s.text(530,88,21,grey,true,tr(ru,"Faster","Быстрее"));
    }else{
        s.text(1084,47,21,grey,true,units);
        s.text(33,106,20,grey,false,tr(ru,"Model","Модель"));
        s.text(415,106,20,grey,true,tr(ru,"Before","Было"));
        s.text(535,106,20,grey,true,tr(ru,"After","Стало"));
        s.text(start,106,19,grey,false,fixed(left,0)+"%");
        s.text(stop,106,19,grey,true,(right>0?"+":Text{})+fixed(right,0)+"%");
        s.text(955,106,20,grey,true,tr(ru,"Change","Разница"));
        s.text(1084,106,20,grey,true,tr(ru,"Faster","Быстрее"));
    }
    int y=first;
    for(const auto& p:samples){
        const auto color=p.d>=0?mint:orange;
        const auto gain=(p.d>=0?"+":Text{})+fmt(p.d,ru)+"%";
        const int yy=narrow?y+58:y-8;
        s.rect(29,y-(narrow?31:40),width-58,1,0,"#2b3653");
        s.text(32,y,narrow?23:22,paper,false,p.name);
        s.text(narrow?529:955,y,narrow?24:25,color,true,gain);
        s.text(narrow?529:1084,narrow?y+42:y,22,grey,true,
               std::to_string(p.wins)+"/"+std::to_string(p.total));
        if(narrow) {
            s.text(32,y+35,21,grey,false,fmt(p.a,ru)+" → "+fmt(p.b,ru));
        }else{
            s.text(415,y,23,grey,true,fmt(p.a,ru));
            s.text(535,y,23,paper,true,fmt(p.b,ru));
        }
        s.rect(start,yy-5,stop-start,10,5,"#29334e");
        const int origin=x(0),to=x(p.d);
        s.rect(std::min(origin,to),yy-5,std::max(1,std::abs(to-origin)),10,4,color);
        if(left<0&&right>0)s.rect(origin-1,yy-12,2,24,1,"#8997b8");
        s.rect(x(p.lo),yy-2,std::max(1,x(p.hi)-x(p.lo)),4,2,paper);
        for(double v:{p.lo,p.hi})s.rect(x(v)-1,yy-8,2,16,1,paper);
        y+=step;
    }
    if(narrow){
        s.text(30,last-5,20,grey,false,tr(ru,"Bar = change across all prompts","Полоса — изменение по всем задачам"));
        s.text(30,last+29,20,grey,false,tr(ru,"White = range after omitting one prompt","Белый отрезок — разброс без одной задачи"));
    }else{
        s.text(32,last+9,20,grey,false,tr(ru,
            "White markers show the range of changes after omitting each prompt in turn.",
            "Белые отрезки показывают разброс результата, если по очереди убрать одну задачу."));
    }
    return s.finish();
}
Text profile_chart(const Entry& previous,const Entry& live,bool small){
    require(previous.id==live.id&&previous.context==live.context&&!live.profile.empty(),"profile identity");
    const std::array<std::pair<View,View>,10> names={{
        {"py_cache","LRU cache"},{"ts_queue","Task queue"},{"go_pool","Worker pool"},
        {"rust_csv","CSV reader"},{"en_sky","Sky colour"},{"en_shop","Short story"},
        {"en_city","City essay"},{"en_clock","Clockwork"},{"ru_rail","Railways"},
        {"ru_weather","Weather"}
    }};
    const int width=small?560:1120;
    const int step=small?65:46;
    const int first=small?175:165;
    const int end=first+10*step;
    Svg s(width,end+(small?45:37),live.name,
          "Earlier and current two-GPU API results in tokens per second. Each measured answer has 320 tokens.");
    s.text(30,48,small?27:33,paper,false,live.name);
    if(!small)s.text(width-32,47,21,grey,true,"Two GPUs  ·  320 tokens per answer");
    auto legend=[&](int x,int y,View color,View caption){
        s.rect(x,y-11,23,9,3,color);s.text(x+32,y,20,paper,false,caption);
    };
    legend(32,94,"#7887af","Earlier");
    legend(168,94,mint,"Current");
    s.text(width-32,94,20,grey,true,"Median tok/s");
    auto rate=[&](const Entry& entry,View task){
        std::vector<double> values;
        for(const auto& v:entry.pair.samples)if(v.task==task)values.push_back(v.rate);
        require(values.size()==(entry.id==muse?1U:2U),"per-prompt observations");
        return median(values);
    };
    double peak=0;
    for(const auto& [key,caption]:names)
        peak=std::max({peak,rate(previous,key),rate(live,key)});
    require(peak>0&&peak<10000,"per-prompt rate");
    const int from=small?32:239,to=small?526:842;
    auto length=[&](double v){return std::max(2,int(std::lround((to-from)*v/peak)));};
    int y=first;
    for(const auto& [key,caption]:names){
        const double a=rate(previous,key),b=rate(live,key);
        s.rect(30,y-(small?39:28),width-60,1,0,"#2b3653");
        s.text(32,y,small?21:22,paper,false,caption);
        s.text(small?393:976,y,small?21:22,grey,true,fmt(a));
        s.text(width-32,y,small?23:24,mint,true,fmt(b));
        const int row=small?y+7:y-18;
        s.rect(from,row,length(a),small?5:6,3,"#7887af");
        s.rect(from,row+(small?8:11),length(b),small?7:10,3,mint);
        y+=step;
    }
    s.text(32,end+(small?6:1),20,grey,false,
           live.id==muse?"One measured response per prompt":"Two measured responses per prompt");
    return s.finish();
}
// The same eight API medians and gains as overview, with two more measured
// timestamps. A median completion time cannot be inferred from a median rate.
Text response_chart(const List& list,bool ru,bool narrow){
    require(list.size()==8,"expected the complete API table");
    const auto title=tr(ru,"Response time on two hosts","Время ответа на двух станциях");
    Svg svg(narrow?560:1120,narrow?1048:614,title,
        tr(ru,"Same API medians as the speed chart. Each bar ends at the 320th token.",
              "Те же медианы API, что на графике скорости. Полоса заканчивается на 320-м токене."));
    std::vector<double> ends;
    double best=0;
    for(const auto& m:list){
        std::vector<double> times;
        for(const auto& sample:m.pair.samples){
            require(sample.tokens==320 && sample.first>0 && sample.last>sample.first,"incomplete timing");
            times.push_back(sample.last);
        }
        ends.push_back(median(times));
        best=std::max(best,m.gain().value_or(0));
    }
    const double limit=std::ceil(*std::max_element(ends.begin(),ends.end()));
    require(limit>0 && limit<600,"invalid time scale");
    auto scale=[=](double seconds){return static_cast<int>(std::lround((narrow?510:183)*seconds/limit));};
    const auto ms=tr(ru," ms"," мс"),sec=tr(ru," s"," с");
    if(narrow){
        svg.text(24,43,27,paper,false,title);
        svg.text(24,77,20,grey,false,tr(ru,"API median  ·  320 tokens per answer","Медиана API  ·  320 токенов в ответе"));
        svg.text(534,77,20,mint,true,tr(ru,"Pair, tok/s","Пара, ток/с"));
    }else{
        svg.text(32,50,31,paper,false,title);
        svg.text(1086,49,21,grey,true,tr(ru,"API median, tok/s  ·  320 tokens per answer",
                                             "Медиана API, ток/с  ·  320 токенов в ответе"));
        svg.text(34,99,19,grey,false,tr(ru,"Model","Модель"));
        svg.text(391,99,19,grey,true,tr(ru,"Single","Одна"));
        svg.text(500,99,19,mint,true,tr(ru,"Pair","Пара"));
        svg.text(632,99,19,grey,true,tr(ru,"Gain","Прирост"));
        svg.text(782,99,19,grey,true,tr(ru,"First token","Первый токен"));
        svg.text(1085,99,19,grey,true,tr(ru,"Time to token 320","До 320-го токена"));
    }
    for(size_t i=0;i<list.size();++i){
        const auto& m=list[i];
        const auto color=m.id==deep?lilac:mint;
        const auto ink=!m.single?grey:m.gain()==best?orange:paper;
        const auto single=m.single?fmt(*m.single,ru):Text("—");
        const auto pair=fmt(m.pair.central(),ru);
        const auto first=fixed(m.pair.first_ms(),0)+Text(ms);
        const auto last=fmt(ends[i],ru)+Text(sec);
        const int y=(narrow?95:113)+static_cast<int>(i)*(narrow?114:55);
        if(narrow){
            if(m.id==deep)svg.rect(13,y,534,110,9,"#27213f");
            svg.text(24,y+29,24,m.id==deep?color:paper,false,m.name);
            svg.text(534,y+29,25,color,true,pair);
            svg.text(24,y+55,19,grey,false,Text(tr(ru,"Single  ","Одна станция  "))+single);
            svg.text(534,y+55,20,ink,true,gain(m,ru));
            svg.rect(25,y+65,510,8,4,"#29334d");
            svg.rect(25,y+65,scale(ends[i]),8,4,color);
            svg.text(24,y+98,19,grey,false,Text(tr(ru,"First token  ","Первый токен  "))+first);
            svg.text(534,y+98,19,paper,true,Text(tr(ru,"320 tokens  ","320 токенов  "))+last);
        }else{
            if(m.id==deep)svg.rect(17,y+2,1086,51,9,"#27213f");
            svg.text(32,y+35,23,m.id==deep?color:paper,false,m.name);
            svg.text(391,y+35,22,grey,true,single);
            svg.text(500,y+35,24,color,true,pair);
            svg.text(632,y+35,22,ink,true,gain(m,ru));
            svg.text(782,y+35,21,grey,true,first);
            svg.rect(805,y+21,183,12,5,"#29334d");
            svg.rect(805,y+21,scale(ends[i]),12,5,color);
            svg.text(1085,y+35,22,paper,true,last);
            svg.rect(31,y+54,1056,1,0,"#28314c");
        }
    }
    if(narrow){
        svg.text(24,1030,18,grey,false,tr(ru,"Bars show total time, including the first token.",
                                             "Полоса показывает полное время ответа."));
    }else{
        svg.text(32,590,19,grey,false,tr(ru,"Shorter bars mean less time from request to final token.",
                                             "Чем короче полоса, тем быстрее готов весь ответ."));
        svg.text(1085,590,19,grey,true,tr(ru,"Gain vs one host","Прирост к одной станции"));
    }
    return svg.finish();
}
Text overview(const List& list,bool ru,bool narrow){
    require(list.size()==8,"adjust chart height for new model count");
    if(narrow)return compact(list,ru);
    Svg svg(1120,614,tr(ru,"Median decode speed","Медианная скорость генерации"),
        tr(ru,"Eight active models, one request at a time. DeepSeek uses a one million token window.",
           "Восемь моделей, по одному запросу. Окно DeepSeek составляет миллион токенов."));
    svg.text(32,50,31,paper,false,tr(ru,"Decode speed","Скорость генерации"));
    svg.text(1086,49,21,grey,true,tr(ru,"API median, tok/s  ·  320 tokens per answer","Медиана API, ток/с  ·  320 токенов в ответе"));
    svg.text(34,99,19,grey,false,tr(ru,"Model","Модель"));svg.text(391,99,19,grey,true,tr(ru,"Single","Одна"));
    svg.text(500,99,19,mint,true,tr(ru,"Pair","Пара"));svg.text(1085,99,19,grey,true,tr(ru,"Gain","Прирост"));
    double fastest=0;
    for(const auto& m:list)fastest=std::max({fastest,m.pair.central(),m.single.value_or(0)});
    auto ceiling=std::ceil(fastest/25)*25;
    require(ceiling>0&&ceiling<=500,"adjust chart scale");
    auto scale=[=](double x){return std::lround(x*403/ceiling);};
    for(int t=0;t<=ceiling;t+=25){
        int x=536+scale(t);svg.text(x+7,99,16,grey,true,std::to_string(t));svg.rect(x,113,1,438,0,"#29334e");
    }
    double best=0;
    for(auto& m:list)best=std::max(best,m.gain().value_or(0));
    int y=113;
    for(auto& m:list){
        auto color=m.id==deep?lilac:mint;
        if(m.id==deep)svg.rect(17,y+2,1086,51,9,"#27213f");
        svg.text(32,y+35,23,m.id==deep?color:paper,false,m.name);
        svg.text(391,y+35,22,grey,true,m.single?fmt(*m.single,ru):"—");
        svg.text(500,y+35,24,color,true,fmt(m.pair.central(),ru));
        svg.rect(536,y+18,scale(m.pair.central()),15,5,color);
        if(m.single)svg.rect(536,y+37,scale(*m.single),4,2,"#8d9cbf");
        svg.text(1085,y+35,22,!m.single?grey:m.gain()==best?orange:paper,true,gain(m,ru));
        svg.rect(31,y+54,1056,1,0,"#28314c");y+=55;
    }
    svg.text(32,590,19,grey,false,tr(ru,"—   No matched single-station measurement","—   Нет сопоставимого замера на одной станции"));
    svg.text(1085,590,19,grey,true,tr(ru,"One stream · two Radeon 8060S","Один поток · две Radeon 8060S"));
    return svg.finish();
}
Text detail(const Entry& ds,const Focus& f,bool ru,bool narrow){
    struct Bar{View label;double rate;View fill;};
    std::array<Bar,3> bars={{{tr(ru,"Code","Код"),f.code,mint},{tr(ru,"Prose","Текст"),f.prose,"#91acf8"},
                              {tr(ru,"All 20","Все 20"),ds.pair.pooled(),lilac}}};
    double max=std::max({f.code,f.prose,ds.pair.pooled()});
    const Text unit=ru?" с":" s";
    auto times=fmt(f.before,ru)+unit+(narrow?" → ":"   →   ")+fmt(f.after,ru)+unit;
    auto ratio=fmt(f.before/f.after,ru)+"×";
    constexpr View title="DeepSeek V4.1 Flash 1214",info="DSpark   /   UD-Q2_K_XL   /   1M";
    const auto middle=fmt(ds.pair.central(),ru);
    const auto caption=tr(ru,"Median of 20 answers","Медиана 20 ответов");
    const auto pooled=tr(ru,"Total tokens / total decode time","Токены / общее время генерации");
    if(narrow){
        Svg svg(560,534,"DeepSeek V4.1 Flash",tr(ru,"20-answer median and pooled rates","Медиана 20 ответов и скорость по общему времени"));
        svg.text(24,47,28,paper,false,title);svg.text(24,88,21,lilac,false,info);
        svg.text(534,88,21,grey,true,tr(ru,"tok/s","ток/с"));
        svg.text(24,141,25,paper,false,caption);
        svg.text(535,141,31,lilac,true,middle);
        svg.rect(25,164,510,1,0,"#343b52");
        svg.text(24,199,21,grey,false,pooled);
        int y=245;
        for(auto& [label,x,color]:bars){
            svg.text(24,y,23,paper,false,label);svg.rect(129,y-21,283,20,7,"#232e48");
            svg.rect(129,y-21,std::lround(x*283/max),20,7,color);svg.text(535,y,27,color,true,fmt(x,ru));y+=53;
        }
        svg.rect(25,388,510,1,0,"#343b52");
        svg.text(25,436,22,grey,false,tr(ru,"C++ loader · separate run at 32K","Загрузчик C++ · отдельно при 32К"));
        svg.text(24,493,29,paper,false,times);svg.text(533,493,35,orange,true,ratio);return svg.finish();
    }
    Svg svg(1120,412,title,tr(ru,"Median and pooled rates at 1M context. Startup is a separate comparison at 32K.",
        "Медиана и общая скорость при окне 1М. Загрузку замеряли отдельно при 32К."));
    svg.text(34,49,28,paper,false,title);svg.text(1084,48,20,lilac,true,info);svg.rect(34,72,1050,1,0,"#343b52");
    auto width=[=](double v){return std::lround(v/std::max(max,50.)*320);};
    svg.text(34,118,24,paper,false,caption);
    svg.text(567,118,30,lilac,true,middle+(ru?" ток/с":" tok/s"));
    svg.text(34,157,19,grey,false,pooled);
    svg.text(567,157,19,grey,true,tr(ru,"tok/s","ток/с"));
    int y=182;
    for(auto& [label,v,color]:bars){
        svg.text(35,y+21,23,paper,false,label);svg.rect(143,y,320,24,7,"#232e48");
        svg.rect(143,y,width(v),24,7,color);svg.text(567,y+24,29,color,true,fmt(v,ru));y+=54;
    }
    int x=143+width(50);
    svg.s<<"<path d=\"M"<<x<<" 170v162\" stroke=\"#f4f7ff\" stroke-width=\"2\" stroke-dasharray=\"4 5\"/>\n";
    svg.text(x+8,348,17,grey,true,"50");
    std::ostringstream line;line<<tr(ru,"≥50 tok/s","≥50 ток/с")<<"  "<<f.fast<<"/8 "<<tr(ru,"code","код")<<"   ·   "<<f.pass<<"/12 "<<tr(ru,"prose","текст");
    svg.text(34,385,19,grey,false,line.str());svg.rect(619,102,1,278,0,"#333e57");
    svg.text(665,118,20,grey,false,tr(ru,"C++ loader · separate 32K run","Загрузчик C++ · отдельно при 32К"));
    svg.text(665,200,55,orange,false,ratio);
    svg.text(665,246,22,paper,false,tr(ru,"Faster startup with sliced reads","Ускорение запуска при чтении по частям"));
    svg.text(665,323,31,paper,false,times);
    svg.text(665,385,19,grey,false,tr(ru,"Mean of two starts per build","Среднее по двум запускам каждой сборки"));
    return svg.finish();
}
}
