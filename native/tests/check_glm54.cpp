// SPDX-License-Identifier: MIT
#include "launch.hpp"
using namespace st;
namespace {
Launch config(Text role,Words opts={},Text name=Text(glm54)){
    Words a={name,role,"--root","/data","--build","/test","--rail","fake0",
             "--nic","lan","--local","fe80::1","--peer","fe80::2"};
    a.insert(a.end(),opts.begin(),opts.end());
    return Launch(std::move(a));
}
Text arg(const Launch& p,View option){
    auto i=std::find(p.argv.begin(),p.argv.end(),option);
    require(i!=p.argv.end()&&i+1!=p.argv.end()&&std::count(p.argv.begin(),p.argv.end(),option)==1,"missing or duplicate option");
    return i[1];
}
void variants(){
    for(Text name:{"iq1-m","loop-iq2"}){
        bool large=name=="loop-iq2";
        for(Text width:{"0","1","2","3","4","5","6","7"}){
            auto spec=width!="0";
            Weights w(glm54,"/data",name+(spec?"-dflash2":""));
            require(w.sources.size()==19u+spec&&w.paths.contains("draft")==spec&&
                    w.size==(large?214613096448ULL:174497593344ULL)+(spec?1132707904ULL:0),"GLM 5.4 input bytes");
            require(w.paths.at("model").filename().string().ends_with("-00001-of-00019.gguf"),"missing first shard");
            for(Text mode:{"base","mask","join","range"}){
                Words options={"--glm54-set",name,"--glm54-mode",mode,"--glm54-draft",width,"--glm54-context","65536"};
                auto p=config("http",options);
                require(p.binary=="/test/llama-glm/bin/llama-server"&&arg(p,"--model")==w.paths.at("model").string(),"coordinator");
                require(arg(p,"--rpc")=="127.0.0.1:51373,127.0.0.1:51372"&&arg(p,"--split-mode")=="tensor"&&arg(p,"--tensor-split")=="1,1","RPC topology");
                require(arg(p,"--ctx-size")=="65536"&&arg(p,"--kv-unified-per-slot")=="65536"&&
                        arg(p,"--cache-type-k")=="q8_0"&&arg(p,"--cache-type-v")=="q8_0","KV layout");
                require(p.vars.contains("STRIX_LOOP_MASK")==(mode!="base")&&
                        p.vars.contains("STRIX_LOOP_TAIL")==one_of(mode,{"join","range"})&&
                        p.vars.contains("STRIX_LOOP_FULL_RANGE")==(mode=="range"),"unexpected graph");
                if(spec)require(arg(p,"--spec-draft-n-max")==width&&arg(p,"--spec-type")=="draft-dflash2"&&
                    arg(p,"--spec-draft-model")=="/data/derived/glm54-dflash2.gguf","unexpected DFlash2 mode");
                else require(p.preview().find("--spec-")==Text::npos,"unexpected draft");
            }
        }
    }
}
void cards(){
    for(Text role:{"rpc0","rpc1"}){
        auto p=config(role,{"--glm54-wire","f32"});
        require(p.binary=="/test/llama-glm-gpu/bin/ggml-rpc-server"&&arg(p,"-H")=="127.0.0.1","card binary");
        require(p.vars.at("MS_PAIR_ROLE")==((role=="rpc0")?"local":"remote")&&
                arg(p,"-p")==((role=="rpc0")?"51372":"51373"),"card role");
        require(p.vars.at("GGML_MS_DEVICE")=="fake0"&&p.vars.at("STRIX_TP_NET_INTERFACE")=="lan"&&
                p.vars.at("MS_PAIR_FP32")=="1"&&p.vars.at("MS_PAIR_PATHS")=="lan fe80::1 fe80::2","card network");
        require(p.argv.size()==6&&p.preview().find(".gguf")==Text::npos,"card must not load a second copy");
        auto grouped=config(role,{"--glm54-wire","f32","--glm54-routes","group"});
        require(!p.vars.contains("GGML_MS_TILE142")&&p.preview()==config(role,{"--glm54-wire","f32","--glm54-routes","off"}).preview(),
                "unexpected expert pairing by default");
        require(p.argv==grouped.argv&&p.binary==grouped.binary&&grouped.vars.at("GGML_MS_TILE142")=="group",
                "missing expert pairing");
        auto twins=config(role,{"--glm54-wire","f32","--glm54-routes","twins"});
        require(!p.vars.contains("STRIX_EXPERT_TWINS")&&!grouped.vars.contains("STRIX_EXPERT_TWINS")&&
                twins.vars.at("STRIX_EXPERT_TWINS")=="1"&&!twins.vars.contains("GGML_MS_TILE142")&&
                twins.binary==p.binary&&twins.argv==p.argv,"bad IQ2_XS expert selection");
        rejects([&]{config(role,{"--glm54-routes","pair"});});
        rejects([&]{config(role,{"--glm54-routes","group"},Text(mini));});
        rejects([&]{config(role,{"--glm54-mode","mask"});});
        rejects([&]{config(role,{"--glm54-upload","paired"});});
    }
}
}
int main(){return command([]{
    variants();cards();
    const Words normal={"--glm54-set","loop-iq2","--glm54-ubatch","2048","--glm54-draft","3",
                        "--glm54-context","32768","--glm54-upload","paired","--glm54-mode","range",
                        "--glm54-exchange","frames"};
    const auto test_edit=[&](Text mode){
        auto options=normal;
        options.insert(options.end(),{"--glm54-edit",mode});
        return config("http",options);
    };
    require(config("http",normal).preview()==test_edit("off").preview(),"edit option default");
    for(Text mode:{"lookup","remap","remap-audit","growing","growing-audit","sampled","sampled-audit","sampled-fields","sampled-fields-audit"}){
        auto p=test_edit(mode);
        const bool lookup=mode=="lookup";
        require(p.vars.contains("STRIX_WEAVE")==mode.starts_with("sampled-fields"),"wrong draft selection");
        if(mode.starts_with("sampled-fields"))require(p.vars.at("STRIX_WEAVE")=="1","missing field predictor");
        require(arg(p,"--spec-type")=="ngram-simple,draft-dflash2"&&
                arg(p,"--spec-ngram-simple-size-n")==Text(lookup?"3":"12")&&
                arg(p,"--spec-ngram-simple-size-m")==Text(lookup?"4":mode.starts_with("sampled")?"1023":mode.starts_with("growing")?"767":"96")&&
                arg(p,"--spec-draft-n-max")=="3"&&
                (lookup?!p.vars.contains("STRIX_SPLICE"):p.vars.at("STRIX_SPLICE")==
                      Text(mode.ends_with("-audit")?"trace":"run")),"edit CLI mismatch");
        rejects([&]{config("http",{"--glm54-edit",mode,"--glm54-ubatch","2048"});});
        rejects([&]{config("http",{"--glm54-edit",mode,"--glm54-draft","3"});});
        for(Text role:{"rpc0","rpc1"})rejects([&]{config(role,{"--glm54-edit",mode});});
    }
    rejects([&]{test_edit("guessed");});
    rejects([&]{test_edit("sampled-fields-extra");});
    for(const auto &[name,value]:std::map<Text,Text>{{"--glm54-set","iq1-m"},{"--glm54-draft","2"},
            {"--glm54-context","8192"},{"--glm54-upload","serial"},{"--glm54-mode","mask"},{"--glm54-exchange","default"}}){
        auto invalid=normal;
        const auto it=std::find(invalid.begin(),invalid.end(),name);
        require(it!=invalid.end()&&it+1!=invalid.end(),"invalid test fixture");
        *(it+1)=value;
        invalid.insert(invalid.end(),{"--glm54-edit","sampled-fields"});
        rejects([&]{config("http",invalid);});
    }
    rejects([&]{config("http",{"--glm54-routes","group"});});
    rejects([&]{config("http",{"--glm54-routes","twins"});});
    for(Text role:{"rpc0","rpc1","http"}){
        auto off=config(role,{"--glm54-tiles","off"});
        auto on=config(role,{"--glm54-tiles","routed"});
        require(off.preview()==config(role).preview()&&!off.vars.contains("STRIX_EXPERT_TILES"),"default tile policy");
        require(off.argv==on.argv&&off.binary==on.binary,"tile policy changed the command");
        if(role!="http")require(on.vars.at("STRIX_EXPERT_TILES")=="1","missing expert tile");
        else require(!on.vars.contains("STRIX_EXPERT_TILES"),"unexpected tile policy on coordinator");
        rejects([&]{config(role,{"--glm54-tiles","trace"});});
        rejects([&]{config(role,{"--glm54-tiles","routed"},Text(mini));});
    }
    auto p=config("http",{"--glm54-kv","f16","--glm54-cache","1024","--glm54-ubatch","256"});
    require(arg(p,"--cache-type-k")=="f16"&&arg(p,"--cache-type-v")=="f16"&&arg(p,"--cache-ram")=="1024"&&
            arg(p,"--ubatch-size")=="256","runtime options");
    require(!p.vars.contains("MS_PAIR_FP32")&&arg(p,"--ctx-size")=="8192","base preset");
    require(p.vars.at("STATION_DIO_STAGE")=="1"&&!p.vars.contains("STRIX_PAIRED_UPLOAD"),"default upload");
    require(!config("http",{"--glm54-upload","original"}).vars.contains("STRIX_PAIRED_UPLOAD"),"control binary");
    require(!config("http",{"--glm54-upload","serial"}).vars.contains("STRIX_PAIRED_UPLOAD"),"serial");
    require(config("http",{"--glm54-upload","paired"}).vars.at("STRIX_PAIRED_UPLOAD")=="on","paired");
    for(Words a:std::vector<Words>{
            {"--glm54-upload","check"},{"--glm54-upload","auto"},
            {"--glm54-set","other"},{"--glm54-mode","autotune"},{"--glm54-context","1024"},{"--glm54-context","1048576"},
            {"--glm54-set","loop-iq2","--glm54-context","262144"},{"--glm54-draft","8"},{"--glm54-draft","00"},
            {"--glm54-draft","-1"},{"--glm54-kv","q4_0"},{"--glm54-wire","0"},{"--glm54-ubatch","4096"},{"--glm54-cache","-1"},
            {"--glm54-set","iq1-m","--glm54-set","loop-iq2"},{"--minimax-draft","dflash2"},{"--ds-profile"}})
        rejects([&]{config("http",a);});
    rejects([]{config("http",{"--glm54-draft","0"},Text(mini));});
    rejects([]{Weights w(glm54,"/test","unlisted");});
    rejects([]{config("rank0");});
});}
