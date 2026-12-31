// SPDX-License-Identifier: MIT
// Standalone A/B measurement using the same loopback client as the public suite.
// Output contains hashes and numeric receipts only. No generated text is executed.
#include "bench.hpp"
#include "../../experiments/field-transfer/series.hpp"
// SPDX-License-Identifier: MIT
#include <string>
#include <utility>
#include <array>
namespace weave_tests {
using std::string;
inline std::pair<string,string> sample(string key,unsigned seed,unsigned rows){
    auto d=[](auto n){return std::to_string(n);};
    string q,r;
    if(key=="binding")q="Generate one C++ declaration per key in the supplied list. Use exactly this form, replacing NUMBER with the supplied digits: inline constexpr int field_NUMBER = NUMBER;\nPreserve line order, return only the declarations. No Markdown fences.\n";
    else if(key=="event")q="Read the following event keys. For each key generate a separate call in TypeScript with the form registerEvent(\"KEY\", dispatch);\nReturn nothing but the calls in order, without Markdown fences.\n";
    else if(key=="ledger")q="Convert this TSV file to a JSON array, in order. Each object must have the fields ref (string), amount (integer), active (boolean). Use true for on and false for off. No other fields or text.\nref\tamount\tactive\n";
    else if(key=="array")q="Return only a compact JSON array. For each new reading, in order, output an object with three fields using the keys rack, status and attempts, in that order. Copy the rack identifier. Set status to the string checked and attempts to the number 1. No Markdown.\nNew readings:\n";
    else if(key=="table")q="Для каждой пары номеров из таблицы составь строку SQL вида INSERT INTO routes (src, dst) VALUES (FROM, TO);\nПодставь числа вместо FROM и TO, порядок строк сохрани. Верни только SQL без разметки.\nFROM\tTO\n";
    else if(key=="switch")q="For each pair of numeric codes generate one line in the form case FIRST: return SECOND; preserving their order. Output just the C++ switch cases, nothing else.\n";
    else return {};
    if(key=="array"||key=="ledger")r="[";
    for(unsigned i=0;i<rows;++i){
        auto x=d(10000+(seed*2789u+i*2819u)%87013u);
        auto y=d(107+(seed*791u+i*331u)%887u);
        if(key=="binding"){
            q+=x+"\n";r+="inline constexpr int field_"+x+" = "+x+";\n";
        }else if(key=="event"){
            q+="event_"+x+"\n";r+="registerEvent(\"event_"+x+"\", dispatch);\n";
        }else if(key=="switch"){
            q+=x+" "+y+"\n";r+="case "+x+": return "+y+";\n";
        }else if(key=="table"){
            q+=x+"\t"+y+"\n";r+="INSERT INTO routes (src, dst) VALUES ("+x+", "+y+");\n";
        }else if(key=="array"){
            constexpr char alpha[]="NDCQWYXJAKFH";
            string id=string("rack-")+alpha[(seed+i*5)%12]+d(10+(seed*19+i*11)%89)+"-"+d(4001+(i*137+seed*29)%3000);
            q+=id+"\n";if(i)r+=",";
            r+="{\"rack\":\""+id+"\",\"status\":\"checked\",\"attempts\":1}";
        }else{
            constexpr char alpha[]="HJRTVPZ";
            auto s=seed+33;
            string id=string("P")+alpha[(s+i)%7]+"."+d(10300+(1297*i+4037*s)%88271);
            auto val=d(200+(seed*13+281*i)%769);
            bool on=(seed+43*i)%5<3;
            q+=id+"\t"+val+"\t"+(on?"on\n":"off\n");
            if(i)r+=",";
            r+="{\"ref\":\""+id+"\",\"amount\":"+val+",\"active\":"+(on?"true":"false")+"}";
        }
    }
    if(key=="array"||key=="ledger")r+="]";
    else r.pop_back();
    return {q,r};
}
} // namespace weave_tests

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
    }else if(task=="locate"||task=="archive"){
        kind="long";budget=48;
        const unsigned size=task=="locate"?670:2400;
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

// SPDX-License-Identifier: MIT
Test transformations(View model,View family,Text task,unsigned seed){
    const auto key=task.substr(5);
    require(one_of(key,{"event","binding","switch","ledger","array","table"}),"invalid transformation key");
    auto [src,dest]=weave_tests::sample(key,seed,68);
    const bool structured=key=="array"||key=="ledger";
    auto body=settings(family,false,0);
    body["messages"]=Json::array({{{"role","user"},{"content",src}}});
    body["temperature"]=0.0;body["max_tokens"]=2048;body["model"]=model;
    body["cache_prompt"]=false;
    body["stream"]=true;body["stream_options"]={{"include_usage",true}};
    return {{{"task",task},{"body",body}},structured?"structured":"code",
        [structured,goal=dest](const Stream&s){
            if(!s.done||s.finish!="stop"||!s.calls.empty())return false;
            if(structured)return strict_json(trim(s.content),parse_json(goal));
            return trim(s.content)==goal;
        }};
}
void check_transform(){
    unsigned count=0;
    for(const Text name:{"event","binding","switch","ledger","array","table"}){
        for(const unsigned seed:{2u,5961u,7251u,100000u}){
            const auto t=transformations("glm54-pair","glm","form_"+name,seed);
            const auto e=weave_tests::sample(name,seed,68);
            require(!e.first.empty()&&!e.second.empty()&&e.first.find(e.second)==Text::npos,"unexpected full output in input");
            const auto &b=t.spec.at("body");
            require(b.at("temperature")==0&&b.at("max_tokens")==2048&&b.at("cache_prompt")==false&&
                    b.at("messages").size()==1&&b.at("messages").at(0).at("content")==e.first,"body");
            Stream m;
            m.finish="stop";m.content=e.second;
            require(!t.valid(m),"partial");
            m.done=true;
            require(t.valid(m),"correct transformation");
            m.finish="length";require(!t.valid(m),"truncated");
            m.finish="stop";m.content=weave_tests::sample(name,seed+1,68).second;
            require(!t.valid(m),"stale input");
            m.content=weave_tests::sample(name,seed,67).second;
            require(!t.valid(m),"missing entry");
            m.content=weave_tests::sample(name,seed,69).second;
            require(!t.valid(m),"extra entry");
            ++count;
        }
    }
    std::cout<<count<<" transformation fixtures passed\n";
}

Test fixed_task(const Suite& suite, View model,View family,Text task,unsigned seed){
    if(task.starts_with("form_"))return transformations(model,family,task,seed);
    if(one_of(task,{"deliver","exclude","bundle","edit_py","migration","ledger","flagged","locate","archive"}))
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
void enrich(Json& row,const Response& r,Text& payload) {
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
int main(int argc,char** argv){
    try{
        if(argc==2&&Text(argv[1])=="--check"){check_transform();return 0;}
        if(argc==2&&Text(argv[1])=="--check-requests"){
            Suite suite;
            field_transfer::verify_inputs(true,[&](View model,View family,Text task,unsigned seed){
                return fixed_task(suite,model,family,task,seed).spec.at("body");
            });
            return 0;
        }
        if(argc>=4&&Text(argv[1])=="--plan"){
            const unsigned seed=integer(argv[2],100000);
            Suite suite;
            for(int i=3;i<argc;++i){
                auto t=fixed_task(suite,"glm54-pair","glm",argv[i],seed);
                std::cout<<argv[i]<<" "<<sha256(t.spec.at("body").dump())<<" "<<t.spec.at("body").at("max_tokens")<<'\n';
            }
            return 0;
        }
        require(argc>=6,"probe PORT MODEL FAMILY SET TASK...");
        const auto port=parse_port(argv[1]); const Text model=argv[2],family=argv[3];
        const unsigned seed=integer(argv[4],100000);
        Suite suite;
        for(int i=5;i<argc;i++){
            Text task=argv[i];
            auto test=fixed_task(suite,model,family,task,seed);
            if(!port)fail("invalid port");
            Text payload;
            auto resp=request(test.spec,port,model,[&](View bytes){payload+=bytes;});
            auto row=resp.stream.summarize(test.spec,resp.seconds);
            // Inter-event timing is a diagnostic only, never rank it as decode speed.
            row["event_rate"]=row.at("rate");row.erase("rate");
            row["valid"]=test.valid(resp.stream);row["type"]=test.group;
            row["request_hash"]=sha256(test.spec.at("body").dump());
            enrich(row,resp,payload);
            row["decode_rate"]=row.at("server").at("predicted_per_second");
            std::cout<<row.dump()<<std::endl;
        }
    }catch(const std::exception&ex){std::cerr<<"probe failed: "<<ex.what()<<'\n';return 2;}
}
