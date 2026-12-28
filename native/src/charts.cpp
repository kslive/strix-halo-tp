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
    Svg svg(560,702,tr(ru,"Pair speeds","Скорость пары"),
        tr(ru,"Eight model medians, tokens per second.","Восемь моделей. Медиана в токенах за секунду."));
    svg.text(24,43,27,paper,false,tr(ru,"Median decode speed","Медианная скорость"));
    svg.text(534,43,21,grey,true,tr(ru,"tok/s","ток/с"));
    svg.rect(24,62,511,1,0,"#354057");
    double max=list.front().pair.central();auto w=[=](double x){return std::lround(510*x/max);};
    int y=103;
    for(auto& m:list){
        auto color=m.id==deep?lilac:mint;
        svg.text(24,y,24,m.id==deep?color:paper,false,m.name);
        svg.text(534,y,25,color,true,fmt(m.pair.central(),ru));
        svg.rect(25,y+13,510,10,5,"#29334d");svg.rect(25,y+13,w(m.pair.central()),10,5,color);
        if(m.single)svg.rect(25,y+28,w(*m.single),4,2,"#8e9dc1");
        y+=71;
    }
    svg.rect(24,660,29,10,4,mint);svg.text(64,672,20,grey,false,tr(ru,"Pair","Две станции"));
    svg.rect(270,663,29,4,2,"#8e9dc1");svg.text(309,672,20,grey,false,tr(ru,"Single","Одна станция"));
    return svg.finish();
}
}
Trials trials(const List& list,const Json& report,const Json& picks,bool held){
    // Use the same selection for every language, table and screen width.
    Trials samples;
    require(picks.is_object()&&!picks.empty(),"select a profile for each trial");
    for(const auto& model:list){
        if(!picks.contains(model.id))continue;
        const auto choice=str(picks.at(model.id));
        const auto questions=held?12U:10U;
        size_t found=0;
        for(const auto& row:report.at("comparisons")){
            if(str(row.at("model"))!=model.id||str(row.at("stage"))!="repeat"||
               str(row.at("suite"))!=(held?"holdout":"short")||str(row.at("from"))!="base"||
               str(row.at("to"))!=choice)continue;
            const auto n=count(row.at("n"));
            const auto wins=count(row.at("wins")),matched=count(row.at("matched"));
            require(n==2*questions&&count(row.at("prompts"))==questions&&wins<=n&&matched<=n,"trial size");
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
Text trial_table(const Trials& samples,bool ru){
    std::ostringstream s;
    s<<tr(ru,"| Model | Profile | Before, tok/s | After, tok/s | Change | Faster | Matched |",
             "| Модель | Профиль | Было, ток/с | Стало, ток/с | Разница | Быстрее | Совпало |")
     <<"\n| :-- | :-- | --: | --: | --: | --: | --: |\n";
    auto rate=[ru](double x){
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
    double range=1;
    for(const auto& p:samples)
        range=std::max({range,std::abs(p.d),std::abs(p.lo),std::abs(p.hi)});
    const int width=narrow?560:1120;
    const int first=narrow?144:180,step=narrow?105:65;
    const int last=first+static_cast<int>(samples.size())*step;
    auto heading=held?tr(ru,"12 unseen prompts","12 новых задач"):
                      tr(ru,"320 tokens per answer","По 320 токенов на ответ");
    Svg s(width,last+(narrow?73:63),heading,
          tr(ru,"Pooled generation rates on two GPUs. Bars show sensitivity to one prompt.",
                "Скорость на двух GPU. Отрезок показывает влияние одной задачи."));
    s.text(30,48,narrow?30:34,paper,false,heading);
    if(narrow){
        s.text(30,85,21,grey,false,tr(ru,"Pooled tok/s before and after","Ток/с по общему времени генерации"));
    }else{
        s.text(1084,47,21,grey,true,tr(ru,"Pair vs pair  /  pooled tok/s","Две станции  /  токенов в секунду"));
        s.text(33,106,20,grey,false,tr(ru,"Model","Модель"));
        s.text(421,106,20,grey,true,tr(ru,"Before","Было"));
        s.text(551,106,20,grey,true,tr(ru,"After","Стало"));
        s.text(630,106,20,grey,false,tr(ru,"Sensitivity","Разброс"));
        s.text(1084,106,20,grey,true,tr(ru,"Change","Разница"));
    }
    const int center=narrow?373:754,half=narrow?137:143;
    auto x=[&](double value){return center+int(std::lround(half*value/std::ceil(range)));};
    if(!narrow) s.rect(center-1,133,2,last-151,1,"#485372");
    int y=first;
    for(const auto& p:samples){
        const auto color=p.d>=0?mint:orange;
        const auto gain=(p.d>=0?"+":Text{})+fmt(p.d,ru)+"%";
        const int yy=narrow?y+31:y-8;
        s.rect(29,y-(narrow?36:40),width-58,1,0,"#2b3653");
        s.text(32,y,narrow?23:22,paper,false,p.name);
        s.text(width-34,y,narrow?24:26,color,true,gain);
        if(narrow) {
            s.text(32,y+40,21,grey,false,fmt(p.a,ru)+" → "+fmt(p.b,ru));
            s.rect(center-1,yy-15,2,30,1,"#7181a7");
        }else{
            s.text(421,y,23,grey,true,fmt(p.a,ru));
            s.text(551,y,23,paper,true,fmt(p.b,ru));
        }
        s.rect(center-half,yy-1,2*half,2,1,"#394566");
        s.rect(x(p.lo),yy-3,std::max(2,x(p.hi)-x(p.lo)),6,3,color);
        for(double v:{p.lo,p.hi})s.rect(x(v)-1,yy-6,2,12,1,color);
        s.rect(x(p.d)-9,yy-9,18,18,9,"#101426");
        s.rect(x(p.d)-6,yy-6,12,12,6,color);
        y+=step;
    }
    if(narrow){
        s.text(30,last-2,20,grey,false,tr(ru,"Dot = change across all prompts","Точка — изменение по всем задачам"));
        s.text(30,last+32,20,grey,false,tr(ru,"Bar = range after leaving out one prompt","Отрезок — разброс без одной задачи"));
    }else{
        s.text(32,last+14,20,grey,false,tr(ru,
            "The dot uses all prompts. The bar shows the range after omitting each prompt in turn.",
            "Точка — все задачи. Отрезок — разброс, если по очереди убрать одну задачу."));
    }
    return s.finish();
}
Text overview(const List& list,bool ru,bool narrow){
    require(list.size()==8,"adjust chart height for new model count");
    if(narrow)return compact(list,ru);
    Svg svg(1120,614,tr(ru,"Median decode speed","Медианная скорость генерации"),
        tr(ru,"Eight active models, one request at a time. DeepSeek uses a one million token window.",
           "Восемь моделей, по одному запросу. Окно DeepSeek составляет миллион токенов."));
    svg.text(32,50,31,paper,false,tr(ru,"Decode speed","Скорость генерации"));
    svg.text(1086,49,21,grey,true,tr(ru,"Median tok/s  ·  320 tokens per answer","Медиана, ток/с  ·  320 токенов в ответе"));
    svg.text(34,99,19,grey,false,tr(ru,"Model","Модель"));svg.text(391,99,19,grey,true,tr(ru,"Single","Одна"));
    svg.text(500,99,19,mint,true,tr(ru,"Pair","Пара"));svg.text(1085,99,19,grey,true,tr(ru,"Gain","Прирост"));
    auto ceiling=std::ceil(list.front().pair.central()/25)*25;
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
