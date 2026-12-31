// SPDX-License-Identifier: MIT
#pragma once
#include "diagnostics.hpp"

namespace st::cycle {
struct Strip {
    Text model;
    Text suite;
    std::vector<std::array<bool,4>> exercises;
    std::array<unsigned,4> count{};
};

// Preserve every position in the suite. Symptoms can co-occur. In
// particular, repeated reasoning is possible even for a correct answer.
inline Strip strip(Text model,const Json& data){
    (void)verify(data);
    Strip out{std::move(model),str(data.at("suite")),{},{}};
    for(const auto& item:data.at("samples")){
        auto flag=[&](View name){return item.at(Text(name)).get<bool>();};
        std::array<bool,4> point={
            flag("valid"),flag("tool_repeat")||flag("reason_repeat")||flag("text_repeat"),
            flag("empty_limit"),flag("invalid_call")
        };
        out.exercises.push_back(point);
        for(unsigned j=0;j<point.size();++j)out.count[j]+=point[j];
    }
    require(!out.exercises.empty()&&out.exercises.size()<=24,"invalid GLM strip");
    return out;
}

// A small fixed set keeps the overview legible. Include the same four
// baseline suites for each 5.4 checkpoint when available. Other settings
// and repeats stay in the individual tables.
inline std::vector<Strip> overview(){
    std::vector<Strip> groups;
    const auto location=root()/"experiments/decoding-loops/results";
    auto add=[&](Text model,Text prefix,Text suite,bool newer){
        const auto file=location/(prefix+"-"+suite+"-703.json");
        if(!fs::exists(file))return;
        const auto doc=json(file);
        require(doc.at("alias")==(newer?"glm54-pair":"glm-pair")&&doc.at("suite")==suite&&
                doc.at("seed")==703,"GLM series label mismatch");
        groups.push_back(strip(std::move(model),doc));
    };
    for(const auto* suite:{"loops","loopcarry","loopcode"})
        add("GLM-5.3 Flash","flash53-pair",suite,false);
    for(const auto* suite:{"loopmini","loops","loopcarry","loopcode"}){
        add("GLM-5.4 Compact IQ1M","compact-q8-32768-base-d0-b128-c0",suite,true);
        add("GLM-5.4 LoopAware IQ2","loopiq2-q8-32768-base-d0-b128-c0",suite,true);
    }
    require(!groups.empty(),"missing GLM reference series");
    return groups;
}
inline Text outcome_line(const std::vector<Strip>& groups,bool ru){
    Text line;
    unsigned n=0,repeated=0;
    for(const auto& row:groups){
        if(row.model!="GLM-5.3 Flash")continue;
        if(!n)line=ru?"**GLM-5.3 Flash** прошла ":"**GLM-5.3 Flash** passed ";
        else line+=", ";
        line+=std::to_string(row.count[0])+"/"+std::to_string(row.exercises.size());
        if(row.suite=="loops")line+=ru?" в диалогах":" in dialogue";
        else if(row.suite=="loopcarry")line+=ru?" с историей":" with prior reasoning";
        else if(row.suite=="loopcode")line+=ru?" на коде":" on source code";
        else fail("unexpected GLM-5.3 group");
        n+=static_cast<unsigned>(row.exercises.size());
        repeated+=row.count[1];
    }
    if(!n)return {};
    line+=ru?". Повторы отмечены в ":". Repetition was flagged in ";
    line+=std::to_string(repeated)+(ru?" из ":" of ")+std::to_string(n);
    return line+(ru?" проверок.":" exercises.");
}
inline Text matrix(const std::vector<Strip>& data,bool ru,bool narrow){
    require(!data.empty()&&data.size()<=11,"invalid GLM overview");
    auto tr=[ru](View en,View local){return Text(ru?local:en);};
    constexpr View mint="#54e3cf",white="#f5f7ff",sky="#bac8e3",orange="#ffa575",
                   muted="#8597bc",lilac="#c1b2ff",blue="#81bdff",track="#334059";
    const std::array<View,4> colors{mint,lilac,orange,blue};
    const std::array<Text,4> labels{tr("Passed","Верно"),tr("Repetition","Повтор"),
        tr("Empty at limit","Лимит без ответа"),tr("Invalid call","Ошибка вызова")};
    const int w=narrow?480:1000,edge=narrow?18:32,margin=narrow?34:58;
    const int top=narrow?116:114,block=narrow?229:218;
    const int h=top+block*int(data.size())+(narrow?88:63);
    std::ostringstream s;
    auto text=[&](int x,int y,int size,int weight,View color,View val,View anchor="start"){
        s<<"<text x=\""<<x<<"\" y=\""<<y<<"\" fill=\""<<color<<"\" font-size=\""<<size
         <<"\" font-weight=\""<<weight<<"\" text-anchor=\""<<anchor<<"\">"<<escape_xml(val)<<"</text>\n";
    };
    auto rect=[&](int x,int y,int width,int height,int radius,View color){
        s<<"<rect x=\""<<x<<"\" y=\""<<y<<"\" width=\""<<width<<"\" height=\""<<height
         <<"\" rx=\""<<radius<<"\" fill=\""<<color<<"\"/>\n";
    };
    const auto title=tr("GLM · tool use and repetition","GLM · инструменты и повторы");
    s<<"<svg xmlns=\"http://www.w3.org/2000/svg\" role=\"img\" width=\""<<w<<"\" height=\""<<h
     <<"\" viewBox=\"0 0 "<<w<<" "<<h<<"\" aria-labelledby=\"head desc\""
     <<" font-family=\"Arial,Helvetica,sans-serif\"><title id=\"head\">"<<title<<"</title>"
     <<"<desc id=\"desc\">"<<tr("One column per exercise in file order. Lit cells indicate recorded outcomes.",
       "Одна задача на столбец в порядке файла. Цветные ячейки показывают зафиксированные исходы.")<<"</desc>\n";
    rect(0,0,w,h,narrow?22:30,"#101426");
    text(edge,narrow?38:45,narrow?25:32,700,white,title);
    if(narrow){
        text(edge,71,18,500,sky,tr("One column per exercise, in order.","Один столбец соответствует одной задаче."));
        text(edge,95,18,500,sky,tr("Color marks each recorded outcome.","Цветом отмечены результаты."));
    }else{
        text(edge,82,21,500,sky,tr("Each column follows one exercise. A colored cell marks an observed outcome.",
             "В каждом столбце одна задача. Цветом отмечено то, что произошло."));
    }
    int y=top;
    for(const auto& row:data){
        const int n=int(row.exercises.size());
        require(n>0&&n<=24,"strip outside chart bounds");
        rect(edge,y,w-2*edge,block-14,16,"#1a223a");
        text(margin,y+34,narrow?21:24,700,white,row.model);
        const auto group=row.suite=="loops"?tr("Dialogue","Диалог"):
                         row.suite=="loopcarry"?tr("History","История"):
                         row.suite=="loopmini"?tr("Short test","Короткий тест"):
                         row.suite=="loopcode"?tr("Source code","Код"):row.suite;
        s<<"<g role=\"group\"><title>"<<escape_xml(row.suite)<<"</title>\n";
        text(w-margin,y+34,narrow?17:20,600,sky,group,"end");
        const int left=narrow?192:265,right=w-margin-(narrow?68:98);
        const int gap=narrow?3:6;
        for(int i=0;i<4;++i){
            const int base=y+73+i*(narrow?38:36);
            text(margin,base,narrow?17:20,500,sky,labels[i]);
            text(w-margin,base,narrow?19:22,700,row.count[i]?colors[i]:muted,
                 std::to_string(row.count[i])+"/"+std::to_string(n),"end");
            const int step=std::min(narrow?30:45,(right-left+gap)/n);
            const int shift=(right-left-(step*n-gap))/2;
            for(int j=0;j<n;++j){
                const bool on=row.exercises[j][i];
                rect(left+shift+step*j,base-(narrow?15:16),step-gap,narrow?17:19,
                     narrow?3:4,on?colors[i]:track);
            }
        }
        s<<"</g>\n";
        y+=block;
    }
    if(narrow){
        text(edge,y+21,17,500,sky,tr("Repetition can occur in a tool call,","Проверяем повторы вызовов, текста"));
        text(edge,y+47,17,500,sky,tr("reasoning or text. Signals can overlap.","и рассуждений. Признаки могут сочетаться."));
    }else{
        text(edge,y+25,19,500,sky,tr("Repetition covers tool calls, reasoning and text. Signals can overlap.",
          "Учитываем повторы вызовов, рассуждений и текста. Признаки могут сочетаться."));
    }
    return s.str()+"</svg>\n";
}
} // namespace st::cycle
