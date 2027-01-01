#include "launch.hpp"
#include <tuple>
using namespace st;
namespace {
Launch plan(View name,View role,Words opts={}){
    Words args={Text(name),Text(role),"--root","/weights","--rail","mock0","--nic","eth0","--local","fe80::1","--peer","fe80::2"};
    args.insert(args.end(),opts.begin(),opts.end());return Launch(std::move(args));
}
Text arg(const Launch& p,View key){
    auto i=std::find(p.argv.begin(),p.argv.end(),key);
    require(i!=p.argv.end()&&++i!=p.argv.end(),"missing argument");return *i;
}
void branch_cache(){
    for(auto model:{deep}){
        for(auto role:{"rank0","rank1"}){
            auto original=plan(model,role);
            const auto off=plan(model,role,{"--branch-cache","off"});
            const auto on=plan(model,role,{"--branch-cache","1"});
            require(original.preview()==off.preview() &&
                    arg(original,"--cache-ram-bytes")=="off","cache default changed");
            auto it=std::find(original.argv.begin(),original.argv.end(),"--cache-ram-bytes");
            *++it="1073741824";
            require(original.preview()==on.preview(),"changed more than a cache bound");
            for(auto bad:{"-1","0","2","1.0","1GiB","1073741824"})
                rejects([&]{plan(model,role,{"--branch-cache",bad});});
            rejects([&]{plan(model,role,{"--branch-cache","off","--branch-cache","1"});});
        }
    }
    for(auto role:{"rank0","rank1"}){
        auto setup=[&](Words extra){
            Words options={Text(muse),role,"--root","/weights","--rail","mock0",
                           "--read-ahead","stride-draft"};
            options.insert(options.end(),extra.begin(),extra.end());
            return Launch(std::move(options));
        };
        auto stock=setup({});
        require(arg(stock,"--cache-ram-bytes")=="off" &&
                setup({"--branch-cache","off"}).preview()==stock.preview(),"Muse default changed");
        auto key=std::find(stock.argv.begin(),stock.argv.end(),"--cache-ram-bytes");
        *++key="1073741824";
        require(setup({"--branch-cache","1"}).preview()==stock.preview(),"unexpected Muse option");
        rejects([&]{setup({"--branch-cache","2"});});
    }
    auto flash=[](View model,View hint){
        for(auto role:{"rank0","rank1"}){
            auto select=[&](View name,View size){
                Words options={Text(model),role,"--root","/weights","--rail","mock0",
                               "--read-ahead",Text(name)};
                if(!size.empty())options.insert(options.end(),{"--branch-cache",Text(size)});
                return Launch(std::move(options));
            };
            auto stock=select(hint,"");
            require(stock.preview()==select(hint,"off").preview() &&
                    arg(stock,"--cache-ram-bytes")=="off","Flash default changed");
            auto it=std::find(stock.argv.begin(),stock.argv.end(),"--cache-ram-bytes");
            *++it="2147483648";
            require(stock.preview()==select(hint,"2").preview(),"unexpected Flash option");
            for(auto bad:{"1","0","2GiB","3","-1","02"})
                rejects([&]{select(hint,bad);});
            rejects([&]{select("base","2");});
            rejects([&]{plan(model,role,{"--branch-cache","2"});});
        }
    };
    flash("qwen38-flash-next-q2","line6");
    flash("qwen38-flash-next-q4","width-fixed");
    for(auto model:{q4,muse})rejects([&]{plan(model,"rank0",{"--branch-cache","1"});});
}
void defaults(){
    size_t n=0;
    for(auto& d:fs::directory_iterator(root()/"models")){
        if(!fs::exists(d.path()/"preset.json"))continue;
        auto name=d.path().filename().string();auto preset=json(d.path()/"preset.json");
        for(auto& role:keys(preset.at("processes"))){
            auto p=plan(name,role);auto s=p.preview();
            require(p.binary.is_absolute()&&s.find("127.0.0.1")!=s.npos&&s.find("0.0.0.0")==s.npos&&s.find('{')==s.npos,"unsafe preview");
            if(role.starts_with("rpc"))require(p.vars.at("MS_PAIR_ROLE")==(role=="rpc0"?"local":"remote"),"RPC mismatch");
            else require(arg(p,"--model")==Weights(name,"/weights").paths.at("model").string(),"manifest mismatch");
            ++n;
        }
    }
    for(auto name:{q4,uncensored,fast,View("qwen38-flash-next-q4"),View("qwen38-27b"),muse,deep})
        for(auto role:{"rank0","rank1"}){
            auto rx4=name==q4||name==deep||name.starts_with("qwen38-flash-next");
            require(plan(name,role).binary.parent_path().filename()==(rx4?"gufo-rx4":"gufo"),"wrong transport build");
        }
    require(n==25,"role coverage");
    rejects([]{plan(q4,"rpc1");});rejects([]{plan("..","rank1");});
    require(!plan(uncensored,"rank1").vars.contains("GUFO_MS_TP_TOOL42"),"unexpected tool policy");
    require(plan(deep,"rank0").preview().find("build/gufo-rx4/gufo")!=Text::npos,"wrong DeepSeek engine");
    require(plan(muse,"rank0").preview().find("build/gufo/gufo")!=Text::npos,"wrong Muse engine");
}
void paired(){
    require(endpoints("lan","fe80::01","fe80::2")=="lan fe80::1 fe80::2","IPv6 normalization");
    for(auto ip:{"fe80::2","fe80::1%lan","::1",""})rejects([&]{endpoints("lan",ip,"fe80::2");});
    rejects([]{endpoints("../nic","fe80::1","fe80::2");});
    auto p=plan(deep,"rank0",{"--context","131072","--no-draft","--read-slice","0"});
    require(arg(p,"--context")=="131072"&&arg(p,"--speculative")=="off"&&p.vars.at("STRIX_READ_SLICE")=="0","DeepSeek control");
    rejects([]{plan(deep,"rank1",{"--context","123"});});rejects([]{plan(q4,"rank0",{"--read-slice","1"});});
    for(auto x:{"0","1","3","4","6"})require(plan(q4,"rank1",{"--policy",x}).vars.at("STRIX_RX_POLICY")==x,"C++ poll policy");
    for(auto x:{"2","5","7"})rejects([&]{plan(q4,"rank1",{"--policy",x});});
    struct Test{View id;Text flag,var;int last;};
    for(auto& t:std::array<Test,5>{{
        {glm,"--experimental-glm-prefix","STRIX_GLM_PREFIX",5},{glm,"--experimental-glm-q6","STRIX_GLM_Q6_ROWS",3},
        {q4,"--experimental-prefetch","STRIX_Q4_PREFETCH",6},{q4,"--experimental-cover","STRIX_TP_COVER",6},
        {q4,"--experimental-q8-rows","STRIX_Q8_ROWS",12}}}){
        for(auto rank:{"rank0","rank1"}){
            require(!plan(t.id,rank).vars.contains(t.var),"experimental option enabled by default");
            for(int i=0;i<=t.last+1;++i){
                auto x=std::to_string(i);Words opts={t.flag,x};
                if(i>t.last||(t.last==12&&i>0&&i<10)){rejects([&]{plan(t.id,rank,opts);});continue;}
                auto v=plan(t.id,rank,opts);
                require(v.vars.at(t.var)==x&&arg(v,"--port")==(t.flag=="--experimental-prefetch"?"8080":"19561"),"experimental overlay");
                rejects([&]{plan(deep,rank,opts);});
            }
        }
    }
    for(auto name:{q4,uncensored})for(auto n:{"100","180"}){
        Words opt={"--experimental-width",n};
        require(plan(name,"rank0",opt).vars.at("GUFO_MS_TP_TEST56")==n,"width");
        rejects([&]{plan(name,"rank1",opt);});
    }
    rejects([]{plan(glm,"rank0",{"--experimental-glm-prefix","0","--experimental-glm-q6","0"});});
    rejects([]{plan(q4,"rank1",{"--experimental-q8-rows","0","--experimental-cover","1"});});
}
void archived(){
    for(Text x:{"reference","q4_0","q5_0"}){
        auto p=plan(big,"http",{"--q397-dense",x});
        require(p.vars.at("GGML_MS_ALIAS106")=="1"&&p.vars.contains("STRIX_Q397_DENSE")==(x!="reference"),"dense mode");
    }
    for(auto scope:{"mixed","mixer","all"}){
        auto p=plan(big,"http",{"--q397-draft","q8_0","--q397-router","bf16","--q397-dense","q4_0","--q397-scope",scope});
        require(p.vars.at("STRIX_Q397_SCOPE")==scope&&p.vars.at("STRIX_Q397_ROUTER").ends_with("/q397-router.gguf")&&
                arg(p,"--spec-draft-model").ends_with("/q397-q8-draft.gguf"),"overlay mismatch");
    }
    for(auto& opt:std::vector<Words>{{"--q397-scope","all"},{"--q397-draft","target-only"},{"--q397-router","q4"},
             {"--q397-dense","bad"},{"--q397-dense","reference","--q397-scope","mixed"},{"--q397-draft","q8_0","--experimental-graphs","shared"}})
        rejects([&]{plan(big,"http",opt);});
    for(auto id:{big,mini}){
        auto flag=id==big?"--experimental-graphs":"--minimax-graphs";
        for(Text choice:{"shared","per-width"}){
            auto p=plan(id,"http",{flag,choice});
            require(p.vars.contains("GGML_MS_WIDTH167")==(choice=="per-width")&&arg(p,"--spec-draft-n-max")==(id==big?"6":"4")&&
                    p.vars.at("GGML_MS_TIME118")=="1","graph options");
        }
        rejects([&]{plan(id,"rpc1",{flag,"shared"});});rejects([&]{plan(id,"http",{flag,"other"});});
    }
    for(Text draft:{"dspark","dflash2","target-only"}){
        auto p=plan(mini,"http",{"--minimax-draft",draft});
        if(draft=="target-only")require(std::none_of(p.argv.begin(),p.argv.end(),[](auto& x){return x.starts_with("--spec-");}),"draft flags");
        else require(arg(p,"--spec-type")=="draft-"+draft,"MiniMax draft");
    }
    for(int i=1;i<=6;++i){
        auto x=std::to_string(i);
        require(arg(plan(mini,"http",{"--minimax-dspark-width",x}),"--spec-draft-n-max")==x,"draft width");
    }
    for(auto& opt:std::vector<Words>{{"--minimax-dspark-width","0"},{"--minimax-dspark-width","7"},{"--minimax-graphs","shared","--minimax-dspark-width","2"},
        {"--minimax-draft","dflash2","--minimax-graphs","shared"},{"--minimax-draft","target-only","--minimax-dspark-width","1"}})
        rejects([&]{plan(mini,"http",opt);});
}
}
int main(){return command([]{defaults();branch_cache();paired();archived();});}
