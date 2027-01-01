#pragma once
// Standalone A/B measurement using the same loopback client as the public suite.
// Output contains hashes and numeric receipts only. No generated text is executed.
#include "bench.hpp"
using namespace st;
namespace {
struct Test {
    Json spec;
    Text group;
    std::function<bool(const Stream&)> valid;
};
Text serial(unsigned set,unsigned i) {
    constexpr char alphabet[]="NDCQWYXJAKFH";
    return Text("rack-")+alphabet[(set+i*5)%12]+std::to_string(10+(set*19+i*11)%89)
           +"-"+std::to_string(4001+(i*137+set*29)%3000);
}
Test custom(View model, View family, Text task, unsigned seed){
    Text input,category,context;
    Json arguments=Json::object(),calls=Json::array(),answer=Json::array(),params;
    bool use_tools=false, long_input=task=="long"||task=="deep", think=task=="reason"||task=="deep", sample=task=="sample";
    if(long_input){
        // Irrelevant prefix is unique to this request. No hidden or system prompt.
        context="Old readings for a separate site. These rows are closed and must not be emitted.\n";
        for(unsigned i=0;i<(task=="deep"?2500:650);i++)
            context+=std::to_string(i+1)+" bay "+serial(seed+7,i)+" ok "+std::to_string((i*97+seed)%991)+"\n";
    }
    if(task=="array"||task=="long"||task=="deep"||task=="sample"||task=="reason"){
        category=sample?"sampled":think?"reasoning":long_input?"long":"structured";
        input="Return only a compact JSON array. For each new reading, in order, output an object with three fields using the keys rack, status and attempts, in that order. Copy the rack identifier. Set status to the string checked and attempts to the number 1. No Markdown.\nNew readings:\n";
        for(unsigned i=0;i<8;i++){
            auto id=serial(seed,i);
            input+=id+"\n";
            answer.push_back({{"rack",id},{"status","checked"},{"attempts",1}});
        }
    }else if(task=="patch"||task=="rename"){
        category="edit";
        input="Change the prefix of every key from pending/ to resolved/ in the JSON file below. Return ONLY the edited JSON object. Preserve the order, labels and all values.\n";
        Json before=Json::object();
        answer=Json::object();
        for(unsigned i=0;i<6;i++) {
            auto id=serial(seed+9,i);
            Json v={{"zone",int((seed+i*3)%7)},{"unit","meter"},{"label",id},{"enabled",true}};
            if(task=="rename")v["description"]="preserve this annotation when renaming the key";
            before["pending/"+id]=v;
            answer["resolved/"+id]=v;
        }
        input+=before.dump();
    }else if(task=="batch"||task=="tools"){
        use_tools=true;category="tools";
        auto n=task=="tools"?5u:1u;
        input=task=="tools"?
              "For each listed code, call inspect_rack once in order. Supply the code exactly, mode quick, retries 2 and region north. No commentary.\n":
              "Call register_batch once with all the following rack codes in order, mode offline and priority 3. No commentary.\n";
        auto prop=[](Text name){return Json{{"type",name}};};
        Json ids=Json::array();
        for(unsigned i=0;i<(n==1?13:n);i++){
            auto code=serial(seed+2,i);input+=code+"\n";ids.push_back(code);
            if(n!=1)calls.push_back({{"code",code},{"mode","quick"},{"retries",2},{"region","north"}});
        }
        Json schema=Json::object();
        if(n==1){
            schema["codes"]={{"type","array"},{"items",prop("string")}};
            schema["mode"]=prop("string"); schema["priority"]=prop("integer");
            calls.push_back({{"codes",ids},{"mode","offline"},{"priority",3}});
        }else{
            schema["code"]=prop("string"); schema["mode"]=prop("string");
            schema["retries"]=prop("integer");schema["region"]=prop("string");
        }
        params={{"type","object"},{"properties",schema},{"required",keys(schema)}};
    }else if(task=="records"){
        category="copy";
        input="Return the following JSON array exactly as received without surrounding Markdown. Keep every field and all values unchanged.\n";
        for(unsigned i=0;i<9;i++)
            answer.push_back({{"package",serial(seed+23,i)},{"ordinal",i+1},{"state","closed"},{"count",i*11+seed}});
        input+=answer.dump();
    }else fail("unknown custom task");
    Text fn=task=="tools"?"inspect_rack":"register_batch";
    auto body=settings(family,think,0);
    body["messages"]=Json::array({{{"role","user"},{"content",context+input}}});
    body["temperature"]=sample?0.65:0.0;
    body["max_tokens"]=think?2048:512;
    body["model"]=model;
    body["stream"]=true;body["stream_options"]={{"include_usage",true}};
    if(sample)body["seed"]=7157;
    if(use_tools){
        Json function={{"name",fn},{"description","Collect an inventory request for processing."},{"parameters",params}};
        body["tools"]=Json::array({{{"type","function"},{"function",function}}});
        body["tool_choice"]="auto";
    }
    return {{{"task",task},{"body",body}},category,[answer,calls,fn,use_tools](const Stream&s){
        if(use_tools){
            if(s.calls.size()!=calls.size()||s.finish!="tool_calls"||!trim(s.content).empty())return false;
            for(size_t i=0;i<calls.size();i++){
                if(!s.calls.contains(i)||s.calls.at(i).first!=fn||!strict_json(s.calls.at(i).second,calls[i]))return false;
            }
            return true;
        }
        return s.calls.empty()&&s.finish=="stop"&&strict_json(trim(s.content),answer);
    }};
}
// Separate transfer tests for function calls, edits and long retrieval.
// The identifiers are generated on the fly, solely from the public seed.
Text parcel(unsigned seed,unsigned slot) {
    constexpr char alphabet[]="HJRTVPZ";
    return Text("P")+alphabet[(seed+slot)%7]+"."+
        std::to_string(10300+(1297*slot+4037*seed)%88271);
}
Test external_case(View model, View family, Text task,unsigned seed) {
    Text prompt,kind,goal;
    auto body=settings(family,false,0);
    using Validator=std::function<bool(const Stream&)>;
    Validator validator;
    unsigned budget=768;
    if(task=="deliver"||task=="exclude"||task=="bundle"){
        const bool merge=task=="bundle",cut=task=="exclude";
        kind="tools";
        Text name=merge?"send_manifest":"route_parcel";
        Json rows=Json::array(),calls=Json::array();
        prompt=merge?"Call send_manifest exactly once with the following list of parcels. Preserve the order and set the service to rail. Do not write a message.\n"
            :"For every parcel below call route_parcel separately. Follow the given order and do not write a message.\n";
        if(cut)prompt+="Omit every line marked HOLD, including the first one. These parcels are not to be routed.\n";
        prompt+="parcel, destination\n";
        for(unsigned j=0;j<(merge?11U:cut?8U:4U);++j){
            auto pkg=parcel(seed+9,j),dest=Text("D")+std::to_string(11+(seed+37*j)%81);
            bool excluded=cut&&j%3==0;
            prompt+=pkg+", "+dest+(excluded?" HOLD":"")+"\n";
            if(!excluded)rows.push_back({{"destination",dest},{"parcel",pkg}});
        }
        Json text={{"type","string"}};
        Json entry={{"type","object"},{"properties",{{"parcel",text},{"destination",text}}},
                    {"required",Json::array({"parcel","destination"})}};
        Json params=entry;
        if(merge) {
            params={{"type","object"},{"properties",{{"service",text},{"parcels",{{"type","array"},{"items",entry}}}}},
                {"required",Json::array({"service","parcels"})}};
            calls.push_back({{"service","rail"},{"parcels",rows}});
        } else calls=rows;
        Json fn={{"name",name},{"parameters",params},{"description","Route the accepted parcels to their destinations."}};
        body["tools"]=Json::array({{{"type","function"},{"function",fn}}});
        body["tool_choice"]="auto";
        validator=[calls,name](const Stream&s){
            if(!trim(s.content).empty()||s.finish!="tool_calls"||calls.size()!=s.calls.size())return false;
            for(size_t i=0;i<calls.size();i++)if(!s.calls.contains(i)||
                s.calls.at(i).first!=name||!strict_json(s.calls.at(i).second,calls.at(i)))return false;
            return true;
        };
    }else if(task=="migration"||task=="edit_py"){
        kind="edit";
        const bool source=task=="edit_py";
        prompt=source?
            "Output this Python file with every reference to LegacyMetric renamed to Metric. Preserve every other character. Return just the unquoted source without Markdown.\n\n":
            "In the SQL below, rename the table audit_logs to history. Preserve all constants and whitespace including the order of statements. Output only the edited SQL without a code block.\n\n";
        auto render=[=](bool after){
            Text rows=source?"from ledger import ":"";
            const Text name=source?(after?"Metric":"LegacyMetric"):(after?"history":"audit_logs");
            if(source) rows+=name+"\n\nregistry = {\n";
            for(unsigned j=0;j<16;++j){
                auto id=parcel(seed+6,j),value=std::to_string(51+(seed+79*j)%941);
                if(source)rows+="    \""+id+"\": "+name+"(limit="+value+", active="+(j%3?"True":"False")+"),\n";
                else rows+="INSERT INTO "+name+" (ref, amount, phase) VALUES ('"+id+"', "+value+", 'open');\n";
            }
            if(source)rows+="}\n";
            return rows;
        };
        prompt+=render(false);goal=render(true);
        validator=[goal](const Stream&s){return s.finish=="stop"&&s.calls.empty()&&trim(s.content)==trim(goal);};
    }else if (task=="ledger"||task=="flagged"){
        kind="structured";
        const bool filter=task=="flagged";
        prompt="Convert this TSV file to a JSON array, in order. Each object must have the fields ref (string), amount (integer), active (boolean). Use true for on and false for off. No other fields or text.\n";
        if(filter)prompt+="Exclude rows with amount less than 400.\n";
        prompt+="ref\tamount\tactive\n";
        Json rows=Json::array();
        for(unsigned j=0;j<(filter?23U:14U);++j) {
            auto id=parcel(seed+33,j);unsigned value=200+(seed*13+281*j)%769;
            bool on=(seed+43*j)%5<3;
            prompt+=id+"\t"+std::to_string(value)+"\t"+(on?"on\n":"off\n");
            if(!filter||value>=400)rows.push_back({{"ref",id},{"amount",value},{"active",on}});
        }
        validator=[rows](const Stream&s){return s.finish=="stop"&&s.calls.empty()&&strict_json(trim(s.content),rows);};
    }else if(task=="locate"||task=="archive"||task=="warehouse"){
        kind="long";budget=48;
        const unsigned size=task=="locate"?670:task=="archive"?2400:11200;
        const unsigned target=(seed*1237+99)%(size-100)+50;
        prompt="Return the parcel ref for invoice "+std::to_string(1000+target)+". Just its value, no punctuation around it.\n";
        for(unsigned j=0;j<size;++j)prompt+="invoice "+std::to_string(1000+j)+" ref "+parcel(seed+1,j)+"\n";
        prompt+="Which ref is assigned to invoice "+std::to_string(1000+target)+"?";
        goal=parcel(seed+1,target);
        validator=[goal](const Stream&s){return s.finish=="stop"&&s.calls.empty()&&trim(s.content)==goal;};
    }else fail("unknown transfer task");
    body["messages"]=Json::array({{{"role","user"},{"content",prompt}}});
    body["temperature"]=0.0;body["max_tokens"]=budget;body["model"]=model;
    body["stream"]=true;body["stream_options"]={{"include_usage",true}};
    return {{{"task",task},{"body",body}},kind,validator};
}

#include "../dialogue/build_cases.hpp"

// Same start, distinct questions. No server state or previous response
// needs to be copied between A and B. The canonical dialogue is replayed.
Test chat_case(View model, View family, Text task, unsigned seed) {
    auto body=settings(family,false,0);
    unsigned n=384;
    const bool other=task=="chat_switch"||task=="chat_branch";
    const bool correction=task=="chat_fix"||task=="chat_later";
    const unsigned base=seed+(other?191:0);
    const auto reference=[&](unsigned i) {
        return parcel(base+(correction && i==11 ? 53:0),i);
    };
    Text intro="Use the following manifest for this conversation. Answer with only the requested ref, without quotes or extra text.\n";
    for(unsigned i=0;i<n;++i)
        intro+="invoice "+std::to_string(3000+i)+" ref "+reference(i)+"\n";
    auto query=[](unsigned k){
        return "Give the exact ref for invoice "+std::to_string(3000+k)+".";
    };
    unsigned depth=0;
    if(task=="chat_new"||task=="chat_switch"||task=="chat_fix")depth=0;
    else if(task=="chat_one"||task=="chat_branch"||task=="chat_later")depth=1;
    else if(task=="chat_two")depth=2;
    else if(task=="chat_back")depth=3;
    else if(task=="chat_four")depth=4;
    else if(task=="chat_fork")depth=2;
    else fail("unknown dialogue step");
    std::array<unsigned,5> plan={11,203,351,57,172};
    if(task=="chat_fork")plan[2]=301;
    if(task=="chat_later")plan[1]=80;
    Json messages=Json::array({{{"role","user"},{"content",intro+"\n"+query(plan[0])}}});
    for(unsigned i=1;i<=depth;++i){
        messages.push_back({{"role","assistant"},{"content",reference(plan[i-1])}});
        messages.push_back({{"role","user"},{"content",query(plan[i])}});
    }
    const auto expected=reference(plan[depth]);
    body["messages"]=std::move(messages);
    body["model"]=model;body["max_tokens"]=35;body["temperature"]=0.0;
    body["stream"]=true;body["stream_options"]={{"include_usage",true}};
    return {{{"task",task},{"body",body}}, depth?"followup":"initial",[expected](const Stream&s){
        return s.done&&s.finish=="stop"&&s.calls.empty()&&trim(s.content)==expected;
    }};
}

[[maybe_unused]] Test fixed_task(const Suite& suite, View model,View family,Text task,unsigned seed){
    if(task.starts_with("build_"))return build_case(model,family,task,seed);
    if(task.starts_with("chat_"))return chat_case(model,family,task,seed);
    if(one_of(task,{"deliver","exclude","bundle","edit_py","migration","ledger","flagged","locate","archive","warehouse"}))
        return external_case(model,family,task,seed);
    if(task.starts_with("extended_")){
        Text base=task.substr(9);
        if (!suite.prompts.at("fixed").contains(base))fail("unknown extended prompt");
        auto spec=suite.spec(model,family,base,0);
        spec["task"]=task;spec["body"]["max_tokens"]=1024;
        return {spec,"free-long",[](const Stream&s){return !s.content.empty()&&s.calls.empty()&&s.done;}};
    }
    if(task=="warm"||suite.prompts["fixed"].contains(task)||suite.prompts["test"].contains(task)||
       task.starts_with("spot_")||task.starts_with("think_spot_")){
        Text group=task=="warm"?"warm":suite.prompts["fixed"].contains(task)?"free":"quality";
        return {suite.spec(model,family,task,0),group,[&suite,task,group](const Stream&s){
            if(group=="warm")return s.done;
            if(group=="free")return !s.content.empty()&&s.calls.empty();
            return suite.grade(task,s).value_or(false);
        }};
    }
    return custom(model,family,task,seed);
}
[[maybe_unused]] void enrich(Json& row,const Response& r,Text& payload) {
    const auto& u=r.stream.usage;
    if(u.contains("prompt_tokens_details")&&u.at("prompt_tokens_details").is_object()&&
       u.at("prompt_tokens_details").contains("cached_tokens"))
        row["cached"]=u.at("prompt_tokens_details").at("cached_tokens");
    const auto& t=r.stream.timings;
    if(t.is_object())for(auto& [key,v]:t.items())if(v.is_number()&&key.size()<=40)row["server"][key]=v;
    // Hash reasoning deltas after the clock has stopped. Chunk boundaries may differ.
    Digest hidden;
    View rest=payload;
    while(!rest.empty()){
        auto n=rest.find('\n');auto line=trim(rest.substr(0,n));
        if(n==View::npos)rest={};else rest.remove_prefix(n+1);
        if(!line.starts_with("data:"))continue;
        line=trim(line.substr(5));if(line.empty()||line=="[DONE]")continue;
        auto frame=parse_json(line);
        if(!frame.contains("choices")||frame["choices"].empty())continue;
        auto& c=frame["choices"][0];
        if(!c.contains("delta")||!c["delta"].is_object())continue;
        const auto& d=c["delta"];hidden.feed(getstr(d,"reasoning_content",getstr(d,"reasoning")));
    }
    row["reason_hash"]=hidden.finish();
}
}
