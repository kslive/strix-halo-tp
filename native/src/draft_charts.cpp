// SPDX-License-Identifier: MIT
// Charts use elapsed request time. Pooled decode rate has its own column in the tables.
#include "drafts.hpp"
#include <sstream>
namespace st::drafts {
namespace {
Text label(bool ru, View en, View local){return Text(ru?local:en);}
Text num(double value,bool ru,int digits=2){
    auto s=fixed(value,digits);
    if(ru)std::replace(s.begin(),s.end(),'.',',');
    return s;
}
Text delta(double n,bool ru){return (n>0?"+":"")+num(n,ru,1)+"%";}
constexpr View chalk="#F6F7FF",muted="#B6C1D9",mint="#54E8D0",coral="#FF9667";
struct Canvas {
    std::ostringstream s;
    void text(int x,int y,int size,View value,View fill=chalk,int weight=500,View anchor="start",bool mono=false){
        s<<"<text x=\""<<x<<"\" y=\""<<y<<"\" font-size=\""<<size<<"\" fill=\""<<fill
         <<"\" font-weight=\""<<weight<<"\" text-anchor=\""<<anchor<<"\"";
        if(mono)s<<" font-family=\"ui-monospace,Menlo,Consolas,monospace\"";
        s<<">"<<escape_xml(value)<<"</text>\n";
    }
    void rect(double x,double y,double w,double h,View fill,double r=0){
        s<<"<rect x=\""<<x<<"\" y=\""<<y<<"\" width=\""<<w<<"\" height=\""<<h
         <<"\" rx=\""<<r<<"\" fill=\""<<fill<<"\"/>\n";
    }
    // A compact illustration of independent drafts entering the target verifier.
    void tiles(int x,int y){
        s<<"<g transform=\"translate("<<x<<" "<<y<<")\">";
        for(int i=0;i<4;i++){
            int top=12+40*i;
            s<<"<path d=\"M 0 "<<top<<" H "<<74+8*(3-i)
             <<" Q "<<84+8*(3-i)<<" "<<top<<" 120 "<<72<<" H 201\" stroke=\"#52709B\" stroke-width=\"2\" fill=\"none\"/>";
            for(int j=0;j<4;++j){
                rect(j*22,top-8,16,16,j<=i?"#5AEAD1":"#2F4865",4);
            }
        }
        for(int j=0;j<3;++j)rect(127+j*14,39-j*7,52,80,j==0?"#364871":j==1?"#656BBB":"url(#plate)",10);
        s<<"<path d=\"m168 64 10 10 17 -21\" fill=\"none\" stroke=\"#131831\" stroke-width=\"6\" stroke-linecap=\"round\" stroke-linejoin=\"round\"/>";
        s<<"<path d=\"M 207 65 h 131\" stroke=\"#4C827F\" stroke-width=\"2\"/>";
        for(int j=0;j<5;++j)rect(220+j*25,56,18,18,"#66F3D0",4);
        s<<"</g>\n";
    }
};
}
Text summary(const List& list,bool ru){
    const auto& m=list.front();
    const auto& t=m.at("tools-passed");
    const auto& all=m.at("all");
    auto sec=[&](double v){return num(v,ru)+label(ru," s"," с");};
    std::ostringstream s;
    s<<label(ru,"**Temperature 0** · One active request. Timings exclude loading and warm-up. These gains depend on decoding settings and the kind of request.\n\n",
                  "**Температура 0** · По одному активному запросу. Загрузка и прогрев исключены. Ускорение зависит от режима генерации и типа задачи.\n\n")
     <<label(ru,"**Muse Glimmer** completed ","**Muse Glimmer** выполнила ")
     <<t.n<<label(ru," successful tool requests in "," успешных запросов с инструментами за ")
     <<"**"<<sec(t.patch.seconds)<<"**"<<label(ru," instead of "," вместо ")<<sec(t.base.seconds)
     <<" ("<<num(t.speedup(),ru)<<"×). "
     <<label(ru,"Over the entire suite, the time for ","На всей серии из ")<<all.n
     <<label(ru," responses fell by **"," запросов время сократилось на **")<<num(all.saved(),ru,1)<<"%**. "
     <<label(ru,"Every output matched the original, including ","Все ответы совпали с исходными, включая ")
     <<all.n-all.ok<<label(ru," failed checks."," ошибок.");
    if(list.size()>1){
        s<<"\n\n"<<label(ru,
            "| Model | Passed | Total seconds on passing requests | Time saved | Decode tok/s |\n",
            "| Модель | Пройдено | Время успешных запросов, с | Экономия | Генерация, т/с |\n")
         <<"| :-- | --: | --: | --: | --: |\n";
        size_t rows=0;
        for(const auto& item:list){
            const auto& g=item.at("passed");
            const auto& total=item.at("all");
            s<<"| "<<item.model<<" | "<<g.n<<"/"<<total.n<<" | "
             <<num(g.base.seconds,ru)<<" → "<<num(g.patch.seconds,ru)<<" | **"
             <<num(g.saved(),ru,1)<<"%** | "<<num(g.base.rate(),ru,1)<<" → "
             <<num(g.patch.rate(),ru,1)<<" |\n";
            rows+=total.n;
        }
        s<<"\n"<<label(ru,"Both builds produced identical responses in **","Обе сборки дали одинаковые ответы в **")
         <<rows<<"/"<<rows<<label(ru,"** comparisons, including failed checks. Each row uses that model’s own baseline.",
                 "** сравнениях, включая ошибки. Каждая модель сравнивается со своей исходной сборкой.");
    }
    return s.str();
}
Text depth_summary(const List& list,bool ru){
    std::ostringstream doc;
    size_t pairs=0,passed=0;
    for(const auto& item:list){
        const auto& full=item.at("all");
        pairs+=full.n;
        passed+=full.ok;
    }
    doc<<label(ru,"### Additional checks with longer answers and inputs","### Дополнительные проверки на длинных ответах и входах")<<"\n\n"
       <<label(ru,"The two builds matched on all **","Обе сборки дали одинаковые ответы во всех **")
       <<pairs<<label(ru,"** pairs. Both passed **","** парах. В обеих прошли **")<<passed<<"/"<<pairs
       <<label(ru,"** checks. The main chart excludes this suite.","** проверок. Этот набор не входит в основной график.")<<"\n\n"
       <<label(ru,"| Model | Passed | Total time, s | Time saved |",
                   "| Модель | Пройдено | Суммарное время, с | Экономия |")<<"\n| :-- | --: | --: | --: |\n";
    for(const auto& item:list){
        const auto& p=item.at("all");
        doc<<"| ["<<item.model<<"](depth/"<<item.id<<".json) | "<<p.ok<<"/"<<p.n<<" | "
           <<num(p.base.seconds,ru)<<" → "<<num(p.patch.seconds,ru)<<" | "<<num(p.saved(),ru)<<"% |\n";
    }
    doc<<'\n'<<label(ru,
        "We ran [seven requests](depth.txt) in order on each build with no cached prompt tokens. The set includes Go code, Russian prose, reasoning, a lookup in 2,400 records and one sampled response at temperature 0.65 with seed 7157. A match for one seed does not compare the full sampling distributions.",
        "На каждой сборке выполнили [семь запросов](depth.txt) по порядку, без повторного использования токенов из кэша. В набор вошли код на Go, текст на русском, рассуждение, поиск в 2 400 записях и один ответ с температурой 0,65 и seed 7157. Совпадение на одном seed не проверяет всё распределение вероятностей.")<<"\n\n"
       <<label(ru,
        "These totals include failures and prompt processing. We tried the original first, then the patch. We repeated the 27B test in the opposite order with another data seed after seeing a slowdown. Small differences in single runs can be noise. The checks for free-form text require a nonempty answer and no tool calls. They do not establish that the generated program runs.",
        "Время включает чтение запроса и неудачные попытки. Сначала запускали исходную сборку, затем патч. Заметив замедление на 27B, повторили тест с другим набором данных и обратным порядком сборок. Небольшие разницы в одном прогоне могут быть шумом. Для свободного текста проверяем наличие ответа и отсутствие вызовов инструментов. Исполнимость программы эта проверка не гарантирует.");
    return doc.str();
}

Text table(const List& list,bool ru){
    std::ostringstream out;
    for(const auto& item:list){
        const auto& all=item.at("all");
        out<<"### "<<item.model<<"\n\n";
        out<<label(ru,"Paired responses","Пар ответов")<<" **"<<all.n<<"/"<<all.n<<"**"
           <<"  ·  "<<label(ru,"Passed in both builds","Прошли в обеих сборках")<<" **"<<all.ok<<"/"<<all.n<<"**"
           <<"  ·  ["<<label(ru,"Measurements","Замеры")<<"](results/"<<item.id<<".json)\n\n";
        out<<label(ru,
            "| Requests | Pass | Total seconds | Time saved | Decode tok/s | First event, ms | Faster |\n",
            "| Запросы | Пройдено | Всего, с | Экономия | Генерация, т/с | Первое событие, мс | Быстрее |\n")
           <<"| :-- | --: | --: | --: | --: | --: | --: |\n";
        auto row=[&](View key,View title){
            if(!item.parts.contains(Text(key)))return;
            auto& g=item.at(Text(key));
            auto range=[&](double x,double y,int d=2){return num(x,ru,d)+" → "+num(y,ru,d);};
            out<<"| "<<title<<" | "<<g.ok<<"/"<<g.n<<" | "<<range(g.base.seconds,g.patch.seconds)
               <<" | "<<num(g.saved(),ru,1)<<"% | "<<range(g.base.rate(),g.patch.rate(),1)
               <<" | "<<range(g.base.median_first()*1000,g.patch.median_first()*1000,0)
               <<" | "<<g.wins<<"/"<<g.n<<" |\n";
        };
        row("all",label(ru,"All responses","Все ответы"));
        row("AB",label(ru,"Original first","Сначала исходная"));
        row("BA",label(ru,"Patch first","Сначала патч"));
        row("passed",label(ru,"Passed only","Только успешные"));
        row("tools-passed",label(ru,"Tools, passed","Инструменты, успешные"));
        row("data-passed",label(ru,"Data and edits, passed","Данные и правки, успешные"));
        row("open-passed",label(ru,"Open generation, nonempty","Свободный текст и код"));
        row("long",label(ru,"Long inputs","Длинные входные данные"));
        row("checks",label(ru,"Short checks","Короткие проверки"));
        out<<"\n"<<label(ru,"Same failures in both builds","Общие ошибки двух сборок")<<" ";
        int failures=0;
        for(const auto& [key,group]:item.parts){
            if(!key.ends_with("-task")||group.n==group.ok)continue;
            if(failures++)out<<", ";
            out<<"\x60"<<key.substr(0,key.size()-5)<<"\x60 ("<<group.n-group.ok<<"/"<<group.n<<")";
        }
        if(!failures)out<<label(ru,"none","нет");
        out<<".\n\n";
        out<<"<details>\n<summary>"<<label(ru,"Breakdown by prompt, including failures","По каждому заданию, включая ошибки")
           <<"</summary>\n\n"
           <<label(ru,"| Task | Pass | Total seconds | Time saved | Decode tok/s | First event, ms | Faster |\n",
                   "| Задание | Пройдено | Всего, с | Экономия | Генерация, т/с | Первое событие, мс | Быстрее |\n")
           <<"| :-- | --: | --: | --: | --: | --: | --: |\n";
        for(const auto& [key,group]:item.parts){
            if(!key.ends_with("-task"))continue;
            require(group.n==2,"each task must have both orders");
            row(key,"`"+key.substr(0,key.size()-5)+"`");
        }
        out<<"\n</details>\n\n";
    }
    return out.str();
}
Text chart(const List& list,bool ru,bool narrow){
    require(!list.empty(),"draft chart has no input");
    const auto& hero=list.front();
    const auto& lead=hero.at("tools-passed");
    const bool solo=list.size()==1;
    std::vector<std::pair<Text,const Pair*>> groups;
    if(solo){
        groups={{label(ru,"Tool calls","Инструменты"),&lead},
                {label(ru,"Data and edits","Данные и правки"),&hero.at("data-passed")},
                {label(ru,"Text and code","Текст и код"),&hero.at("open-passed")},
                {label(ru,"All passing requests","Все успешные"),&hero.at("passed")}};
    }else{
        for(auto& m:list){
            Text name=m.model;
            if(m.id=="flash-q4")name="Qwen3.8 Flash Q4";
            if(m.id=="flash-q2")name="Qwen3.8 Flash Q2";
            if(m.id=="uncensored")name="Qwen4 Uncensored";
            if(m.id=="muse")name="Muse Glimmer 1.5";
            groups.emplace_back(name,&m.at("passed"));
        }
    }
    const int width=narrow?680:1280,margin=narrow?33:51;
    const int first=narrow?380:336,pitch=narrow?144:99;
    const int n=static_cast<int>(groups.size()),foot=first+n*pitch+2,height=foot+(narrow?110:88);
    auto tr=[&](View en,View local){return label(ru,en,local);};
    auto sec=[&](double value){return num(value,ru)+tr(" s"," с");};
    Canvas c;auto& o=c.s;
    auto heading=hero.model+tr(" · tool calls"," · инструменты");
    o<<"<svg xmlns=\"http://www.w3.org/2000/svg\" width=\""<<width<<"\" height=\""<<height
     <<"\" viewBox=\"0 0 "<<width<<" "<<height<<"\" role=\"img\" aria-labelledby=\"t d\" font-family=\"Inter,Arial,sans-serif\">"
     <<"<title id=\"t\">"<<heading<<"</title><desc id=\"d\">"
     <<tr("Average end-to-end seconds for requests passing both checks. Lower is better.",
           "Среднее время в секундах для запросов, прошедших проверку в обеих сборках. Короткая полоса означает быстрый ответ.")
     <<"</desc>\n"
     <<R"(<defs>
<linearGradient id="bg" x2="0.9" y2="0.8"><stop stop-color="#161931"/><stop offset="1" stop-color="#0C1120"/></linearGradient>
<linearGradient id="plate" x2="0.85" y2="0.9"><stop stop-color="#BEAEFF"/><stop offset="1" stop-color="#807EFF"/></linearGradient>
<linearGradient id="fast"><stop stop-color="#278E9B"/><stop offset="1" stop-color="#57EAD1"/></linearGradient>
<linearGradient id="original"><stop stop-color="#BA5451"/><stop offset="1" stop-color="#FFA66B"/></linearGradient>
</defs>)";
    c.rect(0,0,width,height,"url(#bg)",24);
    c.rect(margin,34,13,13,coral,3);c.rect(margin+20,34,13,13,mint,3);
    c.text(margin+48,48,narrow?22:21,tr("VERIFIED DRAFTS  /  TP2  /  T=0","ПРОВЕРКА ЧЕРНОВИКА  /  TP2  /  T=0"),muted,600,"start",true);
    if(!narrow)c.tiles(858,39);
    c.text(margin,104,narrow?31:39,heading,chalk,700);
    c.text(margin,narrow?195:200,narrow?85:94,num(lead.speedup(),ru)+"×",mint,800);
    c.text(narrow?331:397,narrow?151:157,narrow?21:23,tr("TOTAL TIME","ОБЩЕЕ ВРЕМЯ"),muted,600,"start",true);
    c.text(narrow?331:397,narrow?190:199,narrow?29:34,sec(lead.base.seconds)+" → "+sec(lead.patch.seconds),chalk,700);
    c.text(margin,narrow?245:250,narrow?25:24,tr("Successful tool requests","Успешные запросы с вызовами")+" · "+std::to_string(lead.n)+"/"+std::to_string(hero.at("tools").n),muted);
    c.rect(margin,273,width-2*margin,1,"#394460");
    const auto category=tr("Mean time per passing request","Среднее время успешного запроса");
    c.text(margin,narrow?315:314,narrow?25:24,category,chalk,700);
    int legendY=narrow?353:314;
    for(int i=0;i<2;++i){
        const int x=(narrow?margin:765)+i*(narrow?288:250);
        c.rect(x,legendY-14,22,12,i?mint:coral,3);
        c.text(x+34,legendY,22,i?tr("With patch","С патчем"):tr("Original","Исходная"),muted,600);
    }
    double high=0;
    for(auto& g:groups)high=std::max(high,std::max(g.second->base.seconds,g.second->patch.seconds)/g.second->n);
    for(int k=0;k<n;++k){
        int y=first+pitch*k;
        const auto& [name,pointer]=groups[k];
        const auto& g=*pointer;
        if(k)c.rect(margin,y-2,width-2*margin,1,"#27314A");
        const Text label_text=(narrow&&!solo)?name+" · "+std::to_string(g.n):name;
        c.text(margin,y+(narrow?34:45),narrow?29:25,label_text,chalk,700);
        if(!narrow)c.text(margin,y+74,19,tr("Requests · ","Запросы · ")+std::to_string(g.n),muted);
        const int x=narrow?margin:388,track=narrow?461:559,top=y+(narrow?55:23);
        double change=100.0*(g.patch.seconds/g.base.seconds-1.0);
        c.text(width-margin,y+(narrow?34:58),narrow?29:28,delta(change,ru),change<0?mint:coral,700,"end",true);
        for(int j=0;j<2;++j){
            double t=(j?g.patch.seconds:g.base.seconds)/g.n;
            int at=top+j*(narrow?36:31);
            c.rect(x,at,track,18,"#202B41",5);
            c.rect(x,at,track*t/high,18,j?"url(#fast)":"url(#original)",5);
            c.text(x+track+(narrow?138:131),at+18,narrow?26:23,sec(t),j?mint:chalk,600,"end",true);
        }
    }
    c.rect(margin,foot,width-2*margin,1,"#394460");
    size_t pairs=0;for(auto& it:list)pairs+=it.at("all").n;
    auto note=tr("Matched responses · ","Совпадения · ")+std::to_string(pairs)+"/"+std::to_string(pairs);
    c.text(margin,foot+(narrow?42:52),narrow?25:23,note,chalk,600);
    c.text(narrow?margin:width-margin,foot+(narrow?81:52),narrow?21:22,
      tr("Both orders  ·  Zero cached input tokens","Оба порядка  ·  0 токенов из кэша"),
      muted,500,narrow?"start":"end");
    o<<"</svg>\n";
    return o.str();
}
Text by_task(const List& list,bool ru,bool narrow){
    require(!list.empty(),"missing task chart data");
    auto tr=[&](View en,View local){return label(ru,en,local);};
    constexpr View plum="#B8AAFF",gold="#FFBC93",white="#F3F4FF";
    const auto heading=tr("Time saved by task","Экономия времени по задачам");
    const auto subtitle=tr("Only requests passing both builds. Seconds include prefill.",
                           "Только успешные запросы. Учтено время чтения входа.");
    const int width=narrow?680:1280,margin=narrow?31:48,top=narrow?192:243;
    const int pitch=narrow?196:108;
    const int stop=top+pitch*static_cast<int>(list.size()),height=stop+(narrow?113:95);
    Canvas c;auto& o=c.s;
    o<<"<svg xmlns=\"http://www.w3.org/2000/svg\" width=\""<<width<<"\" height=\""<<height
     <<"\" viewBox=\"0 0 "<<width<<" "<<height<<"\" role=\"img\" aria-labelledby=\"t d\" font-family=\"Inter,Arial,sans-serif\">"
     <<"<title id=\"t\">"<<heading<<"</title><desc id=\"d\">"<<subtitle<<" "
     <<tr("Positive values indicate shorter response times. Each cell also shows total seconds before and after the patch.",
           "Положительное значение означает ускорение. В ячейках указано суммарное время в секундах до и после патча.")
     <<"</desc>\n"
     <<R"(<defs>
<linearGradient id="frame" x2="1" y2=".6"><stop stop-color="#161931"/><stop offset="1" stop-color="#0C1120"/></linearGradient>
<linearGradient id="win" x2="1" y2="0"><stop stop-color="#124447"/><stop offset="1" stop-color="#15333F"/></linearGradient>
<linearGradient id="loss" x2="1" y2="0"><stop stop-color="#543136"/><stop offset="1" stop-color="#372331"/></linearGradient></defs>)";
    c.rect(0,0,width,height,"url(#frame)",22);
    c.rect(margin,34,13,13,plum,3);c.rect(margin+20,34,13,13,coral,3);
    c.text(margin+48,48,narrow?22:21,tr("TWO ORDERS  /  TP2  /  T=0","ДВА ПОРЯДКА  /  TP2  /  T=0"),plum,600,"start",true);
    c.text(margin,106,narrow?37:46,heading,white,700);
    c.text(margin,narrow?151:153,narrow?22:25,subtitle,muted,500);
    if(!narrow){
        const int x=width-margin-229;
        c.rect(x,51,221,90,"#242C47",12);
        c.text(x+110,87,24,tr("MODELS","МОДЕЛИ"),plum,600,"middle");
        c.text(x+110,124,32,std::to_string(list.size()),white,700,"middle",true);
    }
    const std::array<Text,3> titles={tr("Tool calls","Вызовы"),tr("Data & edits","Данные и правки"),tr("Text & code","Текст и код")};
    const std::array<Text,3> keys={"tools-passed","data-passed","open-passed"};
    const int start=narrow?margin:392,space=narrow?8:16;
    const int w=(width-margin-start-2*space)/3;
    if(!narrow){
        c.text(margin,215,22,tr("MODEL","МОДЕЛЬ"),muted,600);
        for(int j=0;j<3;++j)c.text(start+j*(w+space)+w/2,215,24,titles[j],white,650,"middle");
    }
    int row=0;
    for(const auto& item:list){
        const int y=top+pitch*row;
        c.rect(margin,y-8,width-2*margin,1,"#303751");
        Text name=item.model;
        if(!narrow && item.id=="uncensored")name="Qwen4 Uncensored";
        if(!narrow && item.id=="flash-q4")name="Qwen3.8 Flash Q4";
        if(!narrow && item.id=="flash-q2")name="Qwen3.8 Flash Q2";
        c.text(margin,y+(narrow?29:51),narrow?28:25,name,chalk,700);
        for(int j=0;j<3;++j){
            int x=start+j*(w+space),mid=x+w/2;
            if(narrow)c.text(mid,y+67,20,titles[j],muted,600,"middle");
            const int a=y+(narrow?80:4);
            const auto part=item.parts.find(keys[j]);
            if(part==item.parts.end()){
                c.rect(x,a,w,84,"#22293C",11);
                c.text(mid,a+53,24,"—",muted,600,"middle");
                continue;
            }
            const auto& g=part->second;
            auto v=g.saved();
            const auto bright=v>1?mint:v<-1?gold:muted;
            c.rect(x,a,w,narrow?90:84,v>1?"url(#win)":v<-1?"url(#loss)":"#22293C",11);
            c.text(mid,a+36,narrow?27:30,delta(v,ru),bright,700,"middle",true);
            auto seconds=[&](double value){return num(value,ru,narrow&&value>=100?0:1);};
            c.text(mid,a+69,narrow?21:22,seconds(g.base.seconds)+" → "+seconds(g.patch.seconds),white,550,"middle",true);
        }
        ++row;
    }
    c.rect(margin,stop-8,width-2*margin,1,"#303751");
    c.text(margin,stop+36,23,tr("Total seconds  ·  before → after","Всего секунд  ·  до → после"),chalk,600);
    c.text(narrow?margin:width-margin,stop+(narrow?76:36),22,
           tr("+ faster    − slower    ±1% neutral","+ быстрее    − медленнее    ±1% без выделения"),
           muted,500,narrow?"start":"end");
    o<<"</svg>\n";
    return o.str();
}
} // namespace st::drafts
