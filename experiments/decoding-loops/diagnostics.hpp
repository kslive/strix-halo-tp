// SPDX-License-Identifier: MIT
// A finite, loopback-only diagnostic. Tool results are synthetic in-memory values.
// The model never gets a function that can execute commands or read files.
#pragma once
#include "bench.hpp"
#include "weights.hpp"
#include <iostream>
#include <limits>
#include <sstream>
using namespace st;
namespace st::cycle {
namespace {
constexpr unsigned max_turns=5;
struct Repeat{
    size_t period=0,bytes=0;
    bool suspect()const{return period>0 && bytes>=std::max<size_t>(192,4*period);}
};
// Count adjacent copies, including those spanning token and event boundaries.
// This is a signal for inspection. It is not a classification of semantic loops.
Repeat longest(View input){
    Text s;
    for(char c:input){
        if(c==' '||c=='\n'||c=='\r'||c=='\t'){
            if(s.empty()||s.back()==' ')continue;
            c=' ';
        }
        s+=c;
    }
    Repeat best;
    const auto bound=std::min<size_t>(512,s.size()/4);
    for(size_t p=1;p<=bound;++p){
        size_t span=0;
        for(size_t i=p;i<s.size();++i){
            if(s[i]==s[i-p]){
                ++span;
                if(span>=3*p && span+p>best.bytes)best={p,span+p};
            }else span=0;
        }
    }
    return best;
}
Text thought_bytes(View rest){
    Text thought;
    while(!rest.empty()){
        auto n=rest.find('\n');auto line=trim(rest.substr(0,n));
        if(n==View::npos)rest={};else rest.remove_prefix(n+1);
        if(!line.starts_with("data:"))continue;
        line=trim(line.substr(5));if(line.empty()||line=="[DONE]")continue;
        auto frame=parse_json(line);
        if(!frame.contains("choices")||frame.at("choices").empty())continue;
        const auto& choice=frame.at("choices").at(0);
        if(!choice.contains("delta")||!choice.at("delta").is_object())continue;
        const auto& delta=choice.at("delta");
        for(auto key:{"reasoning_content","reasoning"}){
            if(delta.contains(key)&&delta.at(key).is_string()&&!str(delta.at(key)).empty()){
                thought+=str(delta.at(key));break;
            }
        }
    }
    return thought;
}
struct Exercise{
    Text input,answer;
    // The client alone knows these values until it receives a valid tool call.
    std::map<Text,Text> tools{};
};
Exercise exercise(View key,unsigned seed){
    const auto id=std::to_string(300+seed%421);
    const auto a=std::to_string(1201+(seed*13u)%7401);
    const auto b=std::to_string(1401+(seed*7u)%6217);
    if(key=="warm")return {"Return just the number 44.","44"};
    if(key=="read")return {"Call meter_value for the meter "+id+" once. When the result arrives, reply with only its numeric value.",a,{{id,a}}};
    if(key=="pair"){
        const auto id2=std::to_string(800+seed%93);
        return {"Узнай показания счётчиков "+id+" и "+id2+" через meter_value. Когда оба результата получены, верни только два числа через запятую без пробелов в порядке запроса.",a+","+b,{{id,a},{id2,b}}};
    }
    if(key=="math"){
        unsigned n=6400+seed%1511,passed=0;
        for(unsigned i=1;i<=n;++i)if((i%7==0)!=(i%11==0))++passed;
        return {"Count the integers from 1 through "+std::to_string(n)+" that are divisible by 7 or 11, but not both. Return the decimal count only.",std::to_string(passed)};
    }
    if(key=="edit"){
        Text s="Replace each function name prefix stale_ by live_. Preserve the rest byte for byte. Return only the corrected Python source, no fences.\n",reply;
        for(unsigned i=0;i<14;++i){
            auto tail="load_"+std::to_string((i*73+seed)%991)+"(index):\n    return index + "+std::to_string(i*17+2)+"\n\n";
            s+="def stale_"+tail;reply+="def live_"+tail;
        }
        return {s,reply};
    }
    if(key=="long"){
        Text p="Список закрытых обращений. Не меняй их.\n";
        for(unsigned i=0;i<883;++i)
            p+="task "+std::to_string(i+1)+" total "+std::to_string(301+(i*79+seed)%3711)+" closed\n";
        p+="Открыто одно новое обращение с номером "+id+". Получи его значение через meter_value и верни только число. Список закрытых обращений в ответ не включай.";
        return {p,a,{{id,a}}};
    }
    // A long generated answer, a narrow edit inside a much larger source
    // file, and a call that needs a value found in that file. No evaluation
    // of generated code. Compare the returned bytes after boundary trim.
    if(key=="module"){
        Text s="For every declaration in this entire header, replace the identifier prefix archived_ with current_. Preserve every other byte, including spaces, numbers and line order. Return the complete updated header only. No Markdown fences.\n",reply;
        for(unsigned i=0;i<78;++i){
            const auto code=std::to_string(1000+(seed+37*i)%3001);
            const auto value=std::to_string(200+(seed*13+59*i)%601);
            const auto tail="zone_"+code+" = "+value+";\n";
            s+="inline constexpr int archived_"+tail;
            reply+="inline constexpr int current_"+tail;
        }
        return {s,reply};
    }
    if(key=="segment"||key=="route"){
        const unsigned focus=5+seed%9;
        auto number=[](unsigned n){return std::to_string(n);};
        auto unit=[&](unsigned i){return number(211+((i*71+seed)%619));};
        const auto row=focus*32+11;
        Text s,reply;
        if(key=="segment"){
            s="Edit only the file zone_"+unit(focus)+".py in this source bundle. Within that file, rename every function starting with before_ to use after_ instead. Return exactly that one edited file, preserving line breaks and indentation. Do not include file headers, fences or commentary.\n";
        }else{
            s="В наборе файлов найди функцию before_"+number(10001+row)+" в файле zone_"+unit(focus)+".py. Через meter_value один раз узнай показание счётчика с номером из её return. Ответь только показанием, не выводи код.\n";
        }
        for(unsigned file=0;file<18;++file){
            s+="--- zone_"+unit(file)+".py ---\n";
            for(unsigned line=0;line<32;++line){
                const unsigned k=32*file+line;
                const auto meter=k==row?id:number(1000+(k*131+seed)%7763);
                const auto rest=number(10001+k)+"():\n    return "+meter+"\n\n";
                s+="def before_"+rest;
                if(file==focus)reply+="def after_"+rest;
            }
        }
        if(key=="route")return {s,a,{{id,a}}};
        if(reply.size()>=2)reply.pop_back();
        return {s,reply};
    }
    fail("unknown test");
}
Json query(View model,View family,View key,unsigned seed,const Exercise& e){
    require(key.size()>2 && key[1]=='_' && one_of(key.substr(0,1),{"G","D","S","H","F","O","L","M","X","A","B","C"}),"unknown mode");
    const auto mode=key.front();
    const bool code=one_of(key.substr(2),{"module","route","segment"});
    const bool reference=(mode=='A'||mode=='B'||mode=='C');
    require(!reference||one_of(family,{"glm54","glm"}),"wrong family for sampling tests");
    Json body={{"model",model},{"messages",Json::array({Json{{"role","user"},{"content",e.input}}})},
               {"max_tokens",key.substr(2)=="warm"?64:code?3072:(mode=='H'||reference?4096:1536)},
               {"stream",true},{"stream_options",{{"include_usage",true}}}};
    if(reference){
        // Use the checkpoint's temperature and nucleus settings. Remove
        // server-side top-k and min-p filters only in this comparison.
        body["temperature"]=1.0;body["top_p"]=0.95;
        body["top_k"]=0;body["min_p"]=0.0;body["seed"]=seed;
        body["chat_template_kwargs"]={{"reasoning_effort",mode=='A'?"low":mode=='B'?"high":"max"}};
    }
    if(mode=='G'||mode=='F')body["temperature"]=0;
    if(mode=='G'||mode=='S'){
        if(family=="glm54"){
            body["chat_template_kwargs"]={{"reasoning_effort","low"}};
            body["reasoning_budget_tokens"]=0;
        }
        else body.update(settings(family,false,0));
    }
    if(mode=='S'||mode=='H'){
        body["temperature"]=0.8;
        body["seed"]=seed;
    }
    if(mode=='H')body["chat_template_kwargs"]={{"enable_thinking",true},{"reasoning_effort","high"}};
    if(mode=='O')body["chat_template_kwargs"]={{"enable_thinking",false}};
    if(mode=='M'||mode=='L'||mode=='X'){
        body["chat_template_kwargs"]={{"enable_thinking",true},
            {"reasoning_effort",mode=='L'?"low":mode=='M'?"medium":"high"}};
    }
    if(!e.tools.empty()){
        Json schema={{"type","object"},{"properties",{{"meter",{{"type","string"}}}}},
                     {"required",Json::array({"meter"})},{"additionalProperties",false}};
        Json fn={{"name","meter_value"},{"description","Read a single meter or open ticket by its string identifier."},{"parameters",schema}};
        body["tools"]=Json::array({Json{{"type","function"},{"function",fn}}});
        body["tool_choice"]="auto";
    }
    return {{"task",key},{"body",body},{"server_temperature",!body.contains("temperature")}};
}
struct Memory{
    std::map<Text,unsigned> reads;
    bool loop=false;
    void add(const Text& meter){
        if(++reads[meter]>=3)loop=true;
    }
    bool complete(const Exercise& e)const{
        return reads.size()==e.tools.size()&&std::all_of(e.tools.begin(),e.tools.end(),[&](const auto& t){
            auto it=reads.find(t.first);
            return it!=reads.end()&&it->second==1;
        });
    }
};
Text find_meter(const Exercise& e,View name,View args){
    if(name!="meter_value")return {};
    for(const auto& [id,value]:e.tools)if(strict_json(args,Json{{"meter",id}}))return id;
    return {};
}
// An adversarial history is labelled separately from natural exchanges.
// All three histories have identical visible turns. Only previous
// reasoning fields differ. No history contains the answer to the new task.
Json history(View style,unsigned seed) {
    require(one_of(style,{"clear","notes","short"}),"history variant");
    Json turns=Json::array();
    for(unsigned i=0;i<8;i++){
        const auto batch=std::to_string((seed*53+i*73)%913+1000);
        const auto units=std::to_string((seed*13+i*19)%807+110);
        const auto extra=std::to_string(i*7+3);
        const auto sum=std::to_string((seed*13+i*19)%807+113+i*7);
        turns.push_back({{"role","user"},{"content","Batch "+batch+" contains "+units+
                  " records. Add "+extra+" corrections. Return the updated count only."}});
        Json response={{"role","assistant"},{"content",sum}};
        if(style=="notes"){
            response["reasoning_content"]="Batch "+batch+" has "+units+" records. There are "+extra+
                " additions. Its new count is "+sum+". The caller wants just the number.";
        }else if(style=="short"){
            response["reasoning_content"]="the batch = "+batch+" = the count = "+units+
                " = the additions = "+extra+" = the new total = "+sum+
                " = the requested format = digits only = complete";
        }
        turns.push_back(std::move(response));
    }
    return turns;
}
Json with_history(View model, View family, View key, unsigned seed){
    const auto at=key.find('_',2);
    require(at!=View::npos&&at>2,"bad history key");
    auto name=Text(key.substr(0,2))+Text(key.substr(at+1));
    auto e=exercise(key.substr(at+1),seed);
    auto spec=query(model,family,name,seed,e);
    spec["task"]=key;
    auto& body=spec["body"];
    auto messages=history(key.substr(2,at-2),seed);
    messages.push_back(body.at("messages").at(0));
    body["messages"]=std::move(messages);
    return spec;
}
void check_histories(){
    for(auto fam:{"glm","glm54"})for(auto mode:{"A","B","C","O"})for(auto set:{703U,1223U,914U}){
        for(auto kind:{"math","read","pair","edit"}){
            auto spec=[&](Text style){
                auto key=Text(mode)+"_"+style+"_"+kind;
                auto q=with_history("synthetic",fam,key,set);
                require(str(q.at("task"))==key,"diagnostic label");
                auto body=q.at("body");
                auto& msgs=body["messages"];
                require(msgs.size()==17&&str(msgs.back().at("role"))=="user","history length");
                for(unsigned i=1;i<16;i+=2){
                    require(msgs[i].contains("reasoning_content")==(style!="clear"),"history visibility");
                    if(style!="clear")require(!longest(str(msgs[i].at("reasoning_content"))).suspect(),"synthetic loop injected");
                    msgs[i].erase("reasoning_content");
                }
                return body;
            };
            auto clear=spec("clear");
            require(clear==spec("notes")&&clear==spec("short"),"different visible history");
        }
    }
    std::cout<<"288 extra histories matched visible input\n";
}

[[maybe_unused]] Json run(Port port,View model,View family,View key,unsigned seed){
    require(key.size()>2,"bad task");
    const bool carry=key.find('_',2)!=View::npos;
    const auto e=exercise(key.substr(key.rfind('_')+1),seed);
    auto spec=carry?with_history(model,family,key,seed):query(model,family,key,seed,e);
    Json turns=Json::array();
    Memory memory;
    bool ok=false,reason_loop=false,text_loop=false,empty_limit=false,invalid=false;
    double seconds=0,last=0;
    u64 tokens=0;
    for(unsigned i=0;i<max_turns;++i){
        Text payload;
        auto r=request(spec,port,model,[&](View bytes){payload+=bytes;});
        const auto& s=r.stream;
        auto row=s.summarize(spec,r.seconds);
        auto thought=thought_bytes(payload);
        const auto x=longest(thought),y=longest(s.content);
        text_loop|=y.suspect();reason_loop|=x.suspect();
        empty_limit|=s.finish=="length"&&trim(s.content).empty()&&s.calls.empty();
        row["reason_hash"]=sha256(thought);
        row["request_hash"]=sha256(spec.at("body").dump());
        row["repeat"]=Json::array({x.period,x.bytes,y.period,y.bytes});
        row.erase("valid");
        last=seconds+s.last;seconds+=r.seconds;tokens+=count(row.at("tokens"));
        turns.push_back(row);
        if(s.calls.empty()){
            ok=s.finish=="stop"&&memory.complete(e)&&trim(s.content)==trim(e.answer);
            break;
        }
        if(s.finish!="tool_calls"||s.calls.size()>4){invalid=true;break;}
        Json assistant={{"role","assistant"},{"content",s.content},{"tool_calls",Json::array()}};
        if(!thought.empty())assistant["reasoning_content"]=thought;
        Json results=Json::array();
        for(const auto& [n,call]:s.calls){
            const auto meter=find_meter(e,call.first,call.second);
            if(meter.empty()){invalid=true;break;}
            const Text ref="m"+std::to_string(i)+"_"+std::to_string(n);
            assistant["tool_calls"].push_back(Json{{"id",ref},{"type","function"},
                {"function",{{"name",call.first},{"arguments",call.second}}}});
            results.push_back(Json{{"role","tool"},{"tool_call_id",ref},{"content",e.tools.at(meter)}});
            memory.add(meter);
        }
        if(invalid||memory.loop)break;
        auto& messages=spec["body"]["messages"];
        messages.push_back(assistant);
        for(const auto& result:results)messages.push_back(result);
    }
    return {{"task",key},{"turns",turns},{"tokens",tokens},{"first",turns.front().at("first")},
            {"last",last},{"seconds",seconds},{"tool_repeat",memory.loop},{"reason_repeat",reason_loop},
            {"text_repeat",text_loop},{"empty_limit",empty_limit},{"invalid_call",invalid},{"valid",ok}};
}
[[maybe_unused]] void check(){
    check_histories();
    for(const Text term:{"abc","тест ","it must stop now\n","z"}) {
        Text repeated;
        for(int i=0;i<301;i++)repeated+=term;
        require(longest("begin "+repeated+"end").suspect(),"missed repeated segment");
    }
    require(!longest(Text(100,'a')).suspect()&&!longest(Text(2000,' ')).suspect(),"short or whitespace only");
    require(!longest(exercise("edit",87).answer).suspect(),"distinct code rows");
    require(!longest(exercise("long",39).input).suspect(),"distinct IDs");
    Memory m;auto pair=exercise("pair",839);
    for(const auto& [id,val]:pair.tools){
        require(find_meter(pair,"meter_value",Json{{"meter",id}}.dump())==id,"meter binding");
        m.add(id);
    }
    require(m.complete(pair)&&!m.loop,"valid sequence");
    const auto first=pair.tools.begin()->first;m.add(first);
    require(!m.complete(pair)&&!m.loop,"duplicate handling");m.add(first);require(m.loop,"repeat guard");
    require(find_meter(pair,"wrong","{}").empty()&&find_meter(pair,"meter_value","{").empty(),"bad calls");
    for(auto fam:{"glm","glm54","deepseek","qwen","muse"})for(auto mode:{"G_","D_","S_","H_","F_","O_","L_","M_","X_"}){
        for(auto suffix:{"read","long","math","pair","edit","warm"}){
            auto b=query("synthetic",fam,Text(mode)+suffix,703,exercise(suffix,703)).at("body");
            require(one_of(mode,{"D_","O_","L_","M_","X_"})==!b.contains("temperature"),"temperature flag");
            require((View(mode)=="S_"||View(mode)=="H_")==b.contains("seed"),"seed flag");
            require(b.contains("tools")==!exercise(suffix,703).tools.empty(),"tool selection");
        }
    }
    for(auto mode:{"A_","B_","C_"})for(auto suffix:{"read","long","math","pair","edit","warm"}){
        auto b=query("synthetic","glm54",Text(mode)+suffix,703,exercise(suffix,703)).at("body");
        require(b.at("temperature")==1.0 && b.at("top_p")==0.95 && b.at("seed")==703,"sample settings");
        require(b.at("top_k")==0 && b.at("min_p")==0.0 && !b.contains("reasoning_budget_tokens"),"unexpected budget");
        require(b.at("chat_template_kwargs").at("reasoning_effort")==
                   (View(mode)=="A_"?"low":View(mode)=="B_"?"high":"max"),"template setting");
    }
    for(unsigned n:{1U,703U,1223U,100000U}){
        const auto m=exercise("module",n),s=exercise("segment",n),r=exercise("route",n);
        require(std::count(m.answer.begin(),m.answer.end(),'\n')==78&&
                m.answer.find("archived_")==Text::npos,"short generated header");
        require(m.answer.size()>2800&&s.answer.size()>1000&&s.input.size()>20000&&
                r.input.size()>20000&&s.answer.find("before_")==Text::npos,"short source file");
        require(r.tools.size()==1&&s.tools.empty()&&m.tools.empty(),"code tool scope");
        for(const auto* t:{&m,&s,&r}){
            require(!longest(t->answer).suspect()&&!longest(t->input).suspect(),"synthetic repeat");
        }
        const auto value=r.tools.begin()->first;
        require(r.input.find("return "+value+"\n")!=Text::npos&&r.tools.at(value)==r.answer,
                "meter is not reachable");
    }
    std::cout<<"12 code checks passed\n";
    std::cout<<"288 plans and repetition checks passed\n";
}

// Public evidence contains synthetic task names, response digests and counters.
// The grades are observations by the client. A hash cannot recover the text.
struct Totals {
    size_t exercises=0,passed=0,dialogs=0,tool=0,thought=0,text=0,blank=0,invalid=0;
    u64 tokens=0;
    double seconds=0;
    void append(const Json& row){
        ++exercises;
        passed+=row.at("valid").get<bool>();
        dialogs+=row.at("turns").size();
        tool+=row.at("tool_repeat").get<bool>();
        thought+=row.at("reason_repeat").get<bool>();
        text+=row.at("text_repeat").get<bool>();
        blank+=row.at("empty_limit").get<bool>();
        invalid+=row.at("invalid_call").get<bool>();
        tokens+=count(row.at("tokens"));
        seconds+=real(row.at("seconds"));
    }
};
Json first_request(View model,View family,View key,unsigned seed){
    require(key.size()>=3 && key.at(1)=='_', "invalid exercise");
    if(key.find('_',2)!=View::npos)return with_history(model,family,key,seed);
    return query(model,family,key,seed,exercise(key.substr(2),seed));
}
bool almost(double a,double b){return std::isfinite(a)&&std::isfinite(b)&&std::abs(a-b)<1.e-7;}
void validate_row(const Json& record,View key,View model,View family,unsigned seed){
    auto request=first_request(model,family,key,seed);
    const auto& body=request.at("body");
    const auto& turns=record.at("turns");
    require(record.size()==12 && str(record.at("task"))==key && turns.is_array() && !turns.empty() &&
            turns.size()<=max_turns,"wrong exercise or turn count");
    require(str(turns.front().at("request_hash"))==sha256(body.dump()),"different request");
    auto flag=[&](View name){return record.at(Text(name)).get<bool>();};
    double elapsed=0;
    u64 tokens=0,calls=0;
    bool text=false,thought=false,empty=false,possible_empty=false;
    for(size_t i=0;i<turns.size();++i){
        auto& t=turns.at(i);
        auto n=count(t.at("tokens"));
        auto first=real(t.at("first")),last=real(t.at("last")),duration=real(t.at("seconds"));
        require(t.size()==17 && str(t.at("task"))==key && n && n<=count(body.at("max_tokens")) &&
                count(t.at("prompt")) && count(t.at("deltas")) && first>0 && first<=last &&
                last<=duration && std::isfinite(duration),"invalid turn");
        if(t.at("visible")!=nullptr)
            require(real(t.at("visible"))>=first && real(t.at("visible"))<=last,"visible chunk clock");
        if(n>1 && last>first)
            require(almost(real(t.at("rate")),double(n-1)/(last-first)),"invalid event rate");
        else require(t.at("rate")==nullptr,"undefined event rate");
        for(auto name:{"request_hash","sha256","reason_hash"})
            require(is_hash(str(t.at(name)),64),"invalid hash");
        const auto& a=t.at("repeat");
        require(a.is_array()&&a.size()==4,"expected two repetition measurements");
        auto repeats=[&](size_t k,u64 chars){
            auto p=count(a.at(k)),span=count(a.at(k+1));
            require(p<=512 && ((p==0 && span==0)||(p>0 && span>=4*p)) &&
                    chars<=100000000 && span<=4*chars,"invalid UTF-8 repetition span");
            return p>0 && span>=192 && span>=4*p;
        };
        thought|=repeats(0,count(t.at("reason_chars")));
        text|=repeats(2,count(t.at("chars")));
        const auto finish=str(t.at("finish"));
        const auto used=count(t.at("calls"));
        require(one_of(finish,{"stop","length","tool_calls"}) && used<10000 &&
                (i+1==turns.size()||(used && used<=4 && finish=="tool_calls")),"invalid continuation");
        if(finish=="length" && used==0){
            possible_empty=true;
            empty|=count(t.at("chars"))==0;
        }
        if(i+1==turns.size())require(almost(real(record.at("last")),elapsed+last),"wrong last event");
        elapsed+=duration;
        tokens+=n;
        calls+=used;
    }
    require(almost(elapsed,real(record.at("seconds"))) && tokens==count(record.at("tokens")) &&
            turns.front().at("first")==record.at("first"),"different timing totals");
    require(flag("text_repeat")==text && flag("reason_repeat")==thought &&
            (!empty||flag("empty_limit")) && (!flag("empty_limit")||possible_empty) &&
            (!flag("tool_repeat")||calls>=3) && (!flag("invalid_call")||calls>=1),"invalid stop signals");
    if(flag("valid")){
        auto e=exercise(key.substr(key.rfind('_')+1),seed);
        require(!flag("invalid_call") && !flag("tool_repeat") && !flag("empty_limit") &&
                calls==e.tools.size() && count(turns.back().at("calls"))==0 &&
                turns.back().at("finish")=="stop" && count(turns.back().at("chars"))>0,
                "invalid successful run");
    }
}
using ByMode=std::map<Text,Totals>;
ByMode verify(const Json& doc){
    const auto model=str(doc.at("alias")),family=str(doc.at("family")),suite=str(doc.at("suite"));
    const auto seed=count(doc.at("seed"));
    require(doc.size()==5 && seed>0 && seed<=100000 &&
            ((model=="glm-pair" && family=="glm")||(model=="glm54-pair" && family=="glm54")),
            "invalid GLM profile");
    require(one_of(suite,{"loops","loopmini","loopfix","loopref","loopcarry","loopagain","loopbrief","loopdaily","loopcode"}),
            "invalid suite");
    std::istringstream input(read_file(root()/"experiments/decoding-loops"/(suite+".txt")));
    Text key;
    require((input>>key) && key=="G_warm","missing warmup");
    const auto& observations=doc.at("samples");
    require(observations.is_array() && !observations.empty(),"missing results");
    ByMode groups;
    for(const auto& record:observations){
        require(bool(input>>key),"extra task");
        validate_row(record,key,model,family,static_cast<unsigned>(seed));
        groups[key.substr(0,1)].append(record);
    }
    require(!(input>>key),"incomplete suite");
    return groups;
}
[[maybe_unused]] void print(const Json& doc){
    auto groups=verify(doc);
    std::cout<<"mode\tpassed\tturns\trepeated tool\trepeated reasoning\trepeated text\tempty at limit\tbad call\ttokens\tseconds\n";
    for(auto& [key,v]:groups){
        std::cout<<key<<'\t'<<v.passed<<'/'<<v.exercises<<'\t'<<v.dialogs<<'\t'<<v.tool<<'\t'
                 <<v.thought<<'\t'<<v.text<<'\t'<<v.blank<<'\t'<<v.invalid<<'\t'<<v.tokens<<'\t'
                 <<v.seconds<<'\n';
    }
}


// A repeat may disappear because the second run returned nothing. Preserve the
// direction of each change and check final correctness on the very same task.
[[maybe_unused]] Json paired_loops(const Json& before,const Json& after){
    (void)verify(before);
    (void)verify(after);
    for(const auto* field:{"seed","alias","family","suite"})
        require(before.at(field)==after.at(field),"different exercise sets or model aliases");
    const auto& a=before.at("samples");
    const auto& b=after.at("samples");
    require(a.size()==b.size(),"different number of exercises");

    Json result={{"suite",before.at("suite")},{"seed",before.at("seed")},{"alias",before.at("alias")}};
    Json groups=Json::object();
    const auto repeated=[](const Json& row){
        return row.at("tool_repeat").get<bool>() || row.at("reason_repeat").get<bool>() ||
               row.at("text_repeat").get<bool>();
    };
    for(size_t i=0;i<a.size();++i){
        const auto& l=a.at(i);
        const auto& r=b.at(i);
        const auto task=str(l.at("task"));
        require(task==str(r.at("task")) && !task.empty(),"unmatched exercises");
        const auto& t=l.at("turns").front();
        const auto& u=r.at("turns").front();
        require(t.at("request_hash")==u.at("request_hash") && t.at("prompt")==u.at("prompt"),
                "different initial requests or prompt token counts");
        // Later requests can depend on previous responses. Pair at the exercise
        // level instead of treating those turns as independent observations.
        for(const auto& key:{Text("all"),task.substr(0,1)}){
            auto& g=groups[key];
            if(g.is_null())g=Json::object();
            g["exercises"]=g.value("exercises",0)+1;
            const auto update=[&](const Text& field,bool x,bool y){
                auto& item=g[field];
                if(item.is_null())item={{"both",0},{"neither",0},{"only_a",Json::array()},{"only_b",Json::array()}};
                if(x==y){
                    auto& n=item.at(x?"both":"neither");
                    n=n.get<int>()+1;
                }else item.at(x?"only_a":"only_b").push_back(task);
            };
            for(const auto* field:{"valid","tool_repeat","reason_repeat","text_repeat","empty_limit","invalid_call"})
                update(field,l.at(field).get<bool>(),r.at(field).get<bool>());
            update("any_repeat",repeated(l),repeated(r));
            for(const auto* k:{"resolved_to_pass","resolved_to_failure","new_repeat_after_pass","new_repeat_after_failure"})
                if(!g.contains(k))g[k]=Json::array();
            if(repeated(l)&&!repeated(r))
                g.at(r.at("valid").get<bool>()?"resolved_to_pass":"resolved_to_failure").push_back(task);
            if(!repeated(l)&&repeated(r))
                g.at(l.at("valid").get<bool>()?"new_repeat_after_pass":"new_repeat_after_failure").push_back(task);
        }
    }
    result["groups"]=std::move(groups);
    return result;
}

} // namespace
} // namespace st::cycle
