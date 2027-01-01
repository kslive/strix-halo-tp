// Launch plans are data. Only execve sees the final, separately validated argument list.
#include "launch.hpp"
#include <arpa/inet.h>
#include <net/if.h>
namespace st {
namespace {
Text render(const Text& value,const Env& mapping){
    if(value.find_first_of("{}")==Text::npos)return value;
    require(value.starts_with('{')&&value.ends_with('}'),"partial placeholder");
    auto key=value.substr(1,value.size()-2);require(identifier(key)&&mapping.contains(key),"unknown placeholder "+key);
    return mapping.at(key);
}
size_t value_index(const Words& v,View flag){
    auto i=std::find(v.begin(),v.end(),flag);
    require(i!=v.end()&&i+1!=v.end()&&std::find(i+1,v.end(),flag)==v.end(),"missing or repeated option "+Text(flag));
    return static_cast<size_t>(i+1-v.begin());
}
void one(const Args& a,std::initializer_list<View> keys){
    require(std::count_if(keys.begin(),keys.end(),[&](View k){return a.has(k);})<=1,"use one experiment at a time");
}
Text draft(const Args& a){return a.get("--q397-draft",a.get("--minimax-draft"));}
Text address(View text){
    in6_addr ip{};char canonical[INET6_ADDRSTRLEN]{};
    require(text.find('%')==text.npos&&::inet_pton(AF_INET6,Text(text).c_str(),&ip)==1&&IN6_IS_ADDR_LINKLOCAL(&ip),"use link-local IPv6 without scope ID");
    syscheck(::inet_ntop(AF_INET6,&ip,canonical,sizeof canonical)!=nullptr,"format IPv6");return canonical;
}
}
Text endpoints(View nic,View a,View b){
    require(identifier(nic),"invalid interface");
    auto first=address(a),second=address(b);
    require(first!=second,"expected two different endpoints");return Text(nic)+" "+first+" "+second;
}
Launch::Launch(Words words,bool pair_format):
    args(std::move(words),{"--root","--build","--rocm","--rail","--nic","--local","--peer","--sockets",
        "--glm54-set","--glm54-mode","--glm54-draft","--glm54-context","--glm54-ubatch","--glm54-cache","--glm54-kv","--glm54-wire","--glm54-exchange","--glm54-tiles","--glm54-routes","--glm54-edit","--glm54-upload",
        "--minimax-draft","--minimax-dspark-width","--minimax-graphs","--experimental-glm-q6","--experimental-glm-prefix",
        "--experimental-prefetch","--experimental-q8-rows","--experimental-cover","--experimental-width","--experimental-graphs","--read-ahead","--branch-cache",
        "--q397-dense","--q397-draft","--q397-router","--q397-scope","--policy","--read-slice","--context","--ds-width","--ds-dense","--ds-experts","--ds-ahead","--ds-overlap","--ds-split","--ds-draw","--ds-batch","--ds-mass","--ds-books","--ds-vocab","--ds-mid","--ds-split-ahead","--ds-join"},
         {"--no-draft","--ds-profile","--run"}),pair(pair_format){
    require(args.positional.size()==2,"expected model and role");
    model=args.positional[0];role=args.positional[1];
    require(!pair||model==q4||model==deep,"use launch for other presets");
    for(auto& [key,v]:args.flags){
        if(key.starts_with("--glm54-"))
            require(model==glm54&&((key=="--glm54-routes"&&role.starts_with("rpc"))||(key!="--glm54-routes"&&role=="http")||key=="--glm54-wire"||key=="--glm54-exchange"||key=="--glm54-tiles"),"invalid GLM 5.4 role or model");
        if(key.starts_with("--q397-"))require(model==big&&role=="http","397B options require its HTTP process");
        if(key.starts_with("--minimax-"))require(model==mini,"wrong MiniMax model");
        if(one_of(key,{"--read-slice","--context","--no-draft","--ds-width","--ds-dense","--ds-experts","--ds-ahead","--ds-overlap","--ds-split","--ds-draw","--ds-batch","--ds-mass","--ds-books","--ds-vocab","--ds-mid","--ds-split-ahead","--ds-join","--ds-profile"}))require(model==deep,"DeepSeek option");
        if(key=="--sockets")require(model==glm,"GLM socket option");
    }
    data=absolute_path(args.need("--root"));rail=args.need("--rail");require(identifier(rail),"invalid RDMA device");
    build=absolute_path(args.get("--build",(root()/"build").string()));rocm=absolute_path(args.get("--rocm",env("ROCM_PATH","/opt/rocm")));
    sockets=args.has("--sockets")?fs::absolute(args.need("--sockets")):data/"sockets";
    Weights inputs(model,data,model==glm54?glm54_inputs(args):draft(args));
    auto p=json(inputs.dir/"preset.json");
    require(p.at("alias")==model&&p.at("processes").contains(role),"preset model or role mismatch");
    auto& process=p.at("processes").at(role);engine=str(p.at("engine"));
    // The Uncensored preset normally uses Gufo. Its reader experiment uses the same RX4 binary as A3B.
    if(model==uncensored&&args.has("--experimental-cover")){
        require(engine=="gufo"&&one_of(args.need("--experimental-cover"),{"0","4"}),"untested Uncensored mode");
        engine="gufo-rx4";
    }
    argv=process.at("args").get<Words>();vars=process.at("env").get<Env>();
    if(args.has("--read-ahead"))read_ahead();
    Env map={{"root",data.string()},{"token",(data/"conf/tp.token").string()},{"rail",rail}};
    for(auto& [key,value]:inputs.paths)map[key]=value.string();
    require((model==glm54)==(engine=="llama-glm"),"GLM 5.4 requires its dedicated engine");
    if(one_of(engine,{"llama-qwen","llama-minimax","llama-glm"})){
        const auto target=(model==glm54&&role!="http")?"llama-glm-gpu":engine;
        binary=build/target/"bin"/(role=="http"?"llama-server":"ggml-rpc-server");
        map["nic"]=args.need("--nic");map["paths"]=endpoints(map.at("nic"),args.need("--local"),args.need("--peer"));
    }else{
        require(one_of(engine,{"laguna","gufo","gufo-rx4","muse"}),"unsupported engine");
        binary=build/(engine=="muse"?"gufo":engine)/"gufo";
    }
    overrides();
    for(auto& arg:argv)arg=render(arg,map);
    require(std::find(argv.begin(),argv.end(),"127.0.0.1")!=argv.end()&&
            std::find(argv.begin(),argv.end(),"0.0.0.0")==argv.end(),"expected loopback preset");
    for(auto& [key,value]:vars){
        require(identifier(key)&&(key.starts_with("GUFO_")||key.starts_with("STRIX_")||key.starts_with("GGML_")||
            key.starts_with("MS_PAIR_")||(model==glm54&&role.starts_with("rpc")&&key=="MS_REDUCE_FRAME"&&value=="131072"&&args.get("--glm54-exchange","default")=="chunk")||one_of(key,{"HIP_VISIBLE_DEVICES","HF_HUB_OFFLINE","LLAMA_DFLASH_DEV","STATION_DIO_STAGE"})),"unexpected environment variable");
        value=render(value,map);
    }
    require(build.string().find(':')==Text::npos&&rocm.string().find(':')==Text::npos,"invalid library search path");
    vars["LD_LIBRARY_PATH"]=join({binary.parent_path().string(),build.string(),(rocm/"lib").string()},":");
}
void Launch::overrides(){
    auto set=[&](View key,const Text& v){argv.at(value_index(argv,key))=v;};
    if(args.has("--branch-cache")){
        const bool glimmer=model==muse && engine=="gufo-rx4" &&
                           args.get("--read-ahead")=="stride-draft";
        const bool flash=engine=="gufo-rx4" && flash_snapshots();
        require((model==deep || glimmer || flash) && one_of(role,{"rank0","rank1"}),
                "use --branch-cache only on a tested two-rank profile");
        const auto choice=args.need("--branch-cache");
        require(choice=="off" || choice==(flash?"2":"1"),"untested snapshot size for this profile");
        require(argv.at(value_index(argv,"--sessions"))=="1" &&
                argv.at(value_index(argv,"--cache-ram-bytes"))=="off" &&
                std::none_of(argv.begin(),argv.end(),[](View key){return key.starts_with("--cache-disk");}),
                "expected the single-session RAM-only baseline");
        set("--cache-ram-bytes",choice=="off"?"off":flash?"2147483648":"1073741824");
    }
    if(model==deep){
        const auto mode=args.get("--read-slice","1");
        require(one_of(mode,{"0","1"}),"unsupported DeepSeek read mode");
        vars["STRIX_READ_SLICE"]=mode;markers.push_back("STRIX_READ_SLICE");
        auto flag=[&](Text key,Text value="1"){vars[key]=value;markers.push_back(key);};
        if(args.has("--ds-width")){
            auto n=args.need("--ds-width");
            require(!args.has("--no-draft")&&one_of(n,{"0","1","2","3","4","5"}),"invalid draft policy");
            flag("STRIX_DSPARK_WIDTH",n);
        }
        for(auto opt:{"--ds-dense","--ds-experts"})if(args.has(opt)){
            auto policy=args.need(opt);
            require(one_of(policy,{"0","1","2"}),"invalid kernel schedule");
            flag(View(opt)=="--ds-dense"?"STRIX_DSPARK_DENSE":"STRIX_DSPARK_EXPERT",policy);
        }
        struct Overlay { const char *option,*environment; char max; };
        constexpr Overlay overlays[]{
            {"--ds-ahead","STRIX_DSPARK_AHEAD",'9'},
            {"--ds-overlap","STRIX_DSPARK_OVERLAP",'9'},
            {"--ds-split","STRIX_DSPARK_SPLIT",'4'},
            {"--ds-draw","STRIX_DSPARK_DRAW",'2'}
        };
        bool selected=false;
        for(const auto& item:overlays)if(args.has(item.option)){
            require(!selected,"choose a single exchange experiment");
            selected=true;
            for(auto key:{"--no-draft","--ds-dense","--ds-experts","--ds-profile","--ds-join"})
                require(!args.has(key),"incompatible decoder overlays");
            auto policy=args.need(item.option);
            require(policy.size()==1&&policy[0]>='0'&&policy[0]<=item.max,"invalid exchange policy");
            flag(item.environment,policy);
        }
        one(args,{"--ds-batch","--ds-mass","--ds-books","--ds-vocab","--ds-mid","--ds-split-ahead"});
        struct Trial { const char* option; const char* variable; char maximum; };
        static constexpr Trial trials[] = {
            {"--ds-batch","STRIX_DSPARK_BATCH",'4'},
            {"--ds-mass","STRIX_DSPARK_MASS",'7'},
            {"--ds-books","STRIX_DSPARK_BOOKS",'3'},
            {"--ds-vocab","STRIX_DSPARK_VOCAB",'4'},
            {"--ds-mid","STRIX_DSPARK_MID",'5'},
            {"--ds-split-ahead","STRIX_DSPARK_SPLIT",'4'}
        };
        for(const auto& trial:trials)if(args.has(trial.option)){
            const auto n=args.need(trial.option);
            require(args.get("--ds-ahead")=="4" && args.get("--ds-width")=="2",
                    "these trials use --ds-ahead 4 --ds-width 2");
            require(n.size()==1&&n[0]>='0'&&n[0]<=trial.maximum,"invalid trial mode");
            flag(trial.variable,n);
        }
        if(args.has("--ds-join")){
            auto choice=args.need("--ds-join");
            require(one_of(choice,{"off","dual","fast","both","pin","all"}),"invalid exchange choice");
            if(one_of(choice,{"dual","both","all"}))flag("STRIX_TP_DUAL_JOIN");
            if(one_of(choice,{"fast","both","all"}))flag("GUFO_MS_TP_FAST_JOIN");
            if(one_of(choice,{"pin","all"}))flag("GUFO_MS_TP_PIN");
        }
        if(args.has("--ds-profile")){
            require(!args.has("--no-draft"),"profile expects draft verification");
            flag("STRIX_STAGE_CYCLES");
        }
        if(args.has("--context")){
            auto n=args.need("--context");require(one_of(n,{"32768","131072","1048576"}),"unsupported context");
            set("--context",n);
        }
        if(args.has("--no-draft")){
            set("--speculative","off");auto i=value_index(argv,"--dspark-model");
            require(argv.at(i)=="{draft}","unexpected draft model");argv.erase(argv.begin()+i-1,argv.begin()+i+1);
        }
    }
    one(args,{"--experimental-width","--experimental-prefetch","--experimental-q8-rows","--experimental-cover","--policy"});
    one(args,{"--experimental-glm-prefix","--experimental-glm-q6"});
    if(args.has("--experimental-width")){
        auto value=args.need("--experimental-width");
        require((model==q4||model==uncensored)&&role=="rank0"&&one_of(value,{"100","180"}),"invalid Qwen4 width");
        vars["GUFO_MS_TP_TEST56"]=value;markers.push_back("GUFO_MS_TP_TEST56");
    }
    struct Mode{Text option,variable;View name;Words allowed;bool test_port;};
    const std::array<Mode,6> modes={{
        {"--policy","STRIX_RX_POLICY",q4,{"0","1","3","4","6"},false},
        {"--experimental-prefetch","STRIX_Q4_PREFETCH",q4,{"0","1","2","3","4","5","6"},false},
        {"--experimental-cover","STRIX_TP_COVER",q4,{"0","1","2","3","4","5","6"},true},
        {"--experimental-q8-rows","STRIX_Q8_ROWS",q4,{"0","10","11","12"},true},
        {"--experimental-glm-prefix","STRIX_GLM_PREFIX",glm,{"0","1","2","3","4","5"},true},
        {"--experimental-glm-q6","STRIX_GLM_Q6_ROWS",glm,{"0","1","2","3"},true}
    }};
    for(auto& item:modes){
        if(!args.has(item.option)&&!(pair&&model==q4&&item.option=="--policy"))continue;
        auto value=args.get(item.option,"0");
        const bool reader=model==uncensored&&item.option=="--experimental-cover";
        require((model==item.name||reader)&&engine==(model==glm?"laguna":"gufo-rx4")&&one_of(role,{"rank0","rank1"})&&
          std::find(item.allowed.begin(),item.allowed.end(),value)!=item.allowed.end(),"unsupported setting for "+item.option);
        vars[item.variable]=value;markers.push_back(item.variable);
        if(item.test_port){
            require(argv.at(value_index(argv,"--port"))=="8080","unexpected port");set("--port","19561");
        }
        if(model==glm)vars["GUFO_MS_TP_TIMING"]="1";
    }
    if(args.has("--experimental-graphs"))require(model==big&&role=="http","397B HTTP graph setting");
    if(model==big||model==mini||model==glm54)llama_options();
}
void Launch::llama_options(){
    auto set=[&](View key,const Text& v){argv.at(value_index(argv,key))=v;};
    if(model==glm54){
        auto transport=args.get("--glm54-wire","default");
        require(one_of(transport,{"default","f32"}),"invalid GLM 5.4 transport");
        if(transport=="f32")vars["MS_PAIR_FP32"]="1";
        auto tiles=args.get("--glm54-tiles","off");
        require(one_of(tiles,{"off","routed","wide"}),"invalid GLM 5.4 Vulkan tile mode");
        const auto channel=args.get("--glm54-exchange","default");
        require(one_of(channel,{"default","chunk","frames","verify"}) &&
                (channel=="default" || transport=="default"),"invalid GLM 5.4 exchange");
        if(role!="http"){
            const auto grouping=args.get("--glm54-routes","off");
            require(one_of(grouping,{"off","group","twins"})&&!vars.contains("GGML_MS_TILE142")&&
                    !vars.contains("STRIX_EXPERT_TWINS"),"invalid GLM 5.4 grouping");
            if(grouping=="twins")vars["STRIX_EXPERT_TWINS"]="1";
            if(grouping=="group")vars["GGML_MS_TILE142"]="group";
            if(channel!="default"){
                require(vars.at("GGML_MS_VERBS")=="2"&&vars.at("GGML_MS_TP_CUT")=="0"&&
                        vars.at("MS_PAIR_ORDER")=="0"&&vars.at("MS_PAIR_DUPLEX")=="1"&&
                        vars.at("MS_PAIR_FRAME")=="131072"&&vars.at("GGML_MS_DUPLEX_MAX")=="131072"&&
                        !vars.contains("GGML_MS_CHUNK147")&&!vars.contains("STRIX_REDUCE_FRAMES"),
                        "unexpected GLM transport settings");
                if(channel=="chunk"){
                    vars["GGML_MS_CHUNK147"]="fast";
                    vars["MS_REDUCE_FRAME"]="131072";
                }else vars["STRIX_REDUCE_FRAMES"]=channel=="verify"?"verify":"on";
            }
            if(tiles=="wide")vars["STRIX_EXPERT_TILES"]="wide";
            if(tiles=="routed")vars["STRIX_EXPERT_TILES"]="1";
            return;
        }
        auto upload=args.get("--glm54-upload","serial");
        require(one_of(upload,{"serial","paired","original"}),"invalid GLM 5.4 upload setting");
        if(upload=="paired")vars["STRIX_PAIRED_UPLOAD"]="on";
        auto policy=args.get("--glm54-mode","base");
        auto window=args.get("--glm54-context","8192"),kv=args.get("--glm54-kv","q8_0");
        auto batch=args.get("--glm54-ubatch","128"),ram=args.get("--glm54-cache","0");
        auto width=args.get("--glm54-draft","0");
        require(one_of(policy,{"base","mask","join","range"}),"invalid GLM 5.4 graph");
        require(one_of(window,{"8192","32768","65536","131072","262144","393216","524288","1048576"}),"invalid GLM 5.4 context");
        require(one_of(batch,{"128","256","512","1024","2048"})&&one_of(ram,{"0","512","1024","2048"}),"invalid GLM 5.4 batch or memory cache");
        require(one_of(kv,{"q8_0","f16"}),"unsupported GLM 5.4 KV type");
        // Conservative per-host envelope in GiB. Free UMA and Vulkan allocation
        // limits still need checking on both machines before starting the model.
        const auto weights=args.get("--glm54-set","iq1-m")=="loop-iq2"?101.72:82.53;
        const double cache=(kv=="q8_0"?49.42:92.99)*integer(window)/1048576.;
        if(integer(batch)>512)require(integer(window)<=32768 && ram=="0" && kv=="q8_0" && tiles=="off",
                                      "unsupported large GLM 5.4 microbatch");
        const double staging=batch=="2048"?6.:batch=="1024"?2.:0.;
        const double reserve=9.5+staging+integer(ram)/1024.+(width=="0"?0.:1.);
        require(weights+cache+reserve<123.,"estimated GLM 5.4 memory exceeds the paired preset");
        set("--ctx-size",window);set("--kv-unified-per-slot",window);
        set("--cache-type-k",kv);set("--cache-type-v",kv);
        set("--ubatch-size",batch);set("--cache-ram",ram);
        if(policy!="base")vars["STRIX_LOOP_MASK"]="1";
        if(policy=="join"||policy=="range")vars["STRIX_LOOP_TAIL"]="1";
        if(policy=="range")vars["STRIX_LOOP_FULL_RANGE"]="1";
        const auto edits=args.get("--glm54-edit","off");
        require(one_of(edits,{"off","lookup","remap","remap-audit","growing","growing-audit","sampled","sampled-audit","sampled-fields","sampled-fields-audit"})&&
                !vars.contains("STRIX_SPLICE")&&!vars.contains("STRIX_WEAVE"),"invalid edit proposer");
        if(edits!="off"){
            require(width!="0"&&batch=="2048"&&kv=="q8_0"&&ram=="0","edit proposer needs DFlash2 and a 2048 microbatch");
            const bool lookup=edits=="lookup", growing=edits.starts_with("growing");
            argv.insert(argv.end(),{"--spec-ngram-simple-size-n",lookup?"3":"12",
                        "--spec-ngram-simple-size-m",lookup?"4":edits.starts_with("sampled")?"1023":growing?"767":"96"});
            if(edits.starts_with("sampled-fields")){
                require(args.get("--glm54-set","iq1-m")=="loop-iq2"&&width=="3"&&window=="32768"&&
                        policy=="range"&&upload=="paired"&&channel=="frames","use the tested GLM record preset");
                vars["STRIX_WEAVE"]="1";
            }
            if(!lookup)vars["STRIX_SPLICE"]=edits.ends_with("-audit")?"trace":"run";
        }
        if(width!="0")argv.insert(argv.end(),{"--spec-type",edits=="off"?"draft-dflash2":"ngram-simple,draft-dflash2",
              "--spec-draft-n-max",width,
              "--spec-draft-model","{draft}","--spec-draft-device","Vulkan0","--spec-draft-ngl","all"});
        return;
    }
    if(model==mini){
        auto choice=args.get("--minimax-draft","dspark");
        if(role=="http"&&choice=="target-only"){
            auto first=value_index(argv,"--spec-type")-1;
            Words expected={"--spec-type","--spec-draft-n-max","--spec-draft-model","--spec-draft-device","--spec-draft-ngl"};
            require(argv.size()==first+2*expected.size(),"draft arguments changed");
            for(size_t i=0;i<expected.size();++i)require(argv.at(first+2*i)==expected[i],"draft options changed");
            argv.resize(first);
        }else if(role=="http"&&choice=="dflash2"){
            set("--spec-type","draft-dflash2");set("--spec-draft-n-max","4");
        }
        one(args,{"--minimax-dspark-width","--minimax-graphs"});
        if(args.has("--minimax-dspark-width")||args.has("--minimax-graphs"))
            require(role=="http"&&choice=="dspark","use with MiniMax DSpark HTTP only");
        if(args.has("--minimax-dspark-width")){
            auto n=args.need("--minimax-dspark-width");require(n.size()==1&&integer(n,6)>0,"width must be 1 to 6");set("--spec-draft-n-max",n);
        }
        if(args.has("--minimax-graphs")){
            auto m=args.need("--minimax-graphs");require(one_of(m,{"shared","per-width"}),"invalid graph setting");
            set("--spec-draft-n-max","4");argv.insert(argv.end(),{"--spec-draft-p-min","0.45"});vars["GGML_MS_TIME118"]="1";
            if(m=="per-width"){vars["GGML_MS_BANK126"]="1";vars["GGML_MS_WIDTH167"]="1";}
        }
        return;
    }
    const auto router=args.get("--q397-router"),source=args.get("--q397-draft");
    require(one_of(router,{"","bf16"})&&one_of(source,{"","q4_k_m","q8_0"}),"invalid 397B input");
    auto dense=args.get("--q397-dense",(!router.empty()||!source.empty())?"reference":"");
    if(!dense.empty()||args.has("--q397-scope")){
        auto scope=args.get("--q397-scope","all");
        require(!args.has("--experimental-graphs")&&one_of(dense,{"reference","q4_0","q5_0"})&&
            one_of(scope,{"all","mixed","mixer"})&&!(dense=="reference"&&args.has("--q397-scope")),"invalid 397B dense experiment");
        vars["GGML_MS_ALIAS106"]="1";
        if(!router.empty())vars["STRIX_Q397_ROUTER"]=(data/"derived/q397-router.gguf").string();
        if(dense!="reference"){
            vars["STRIX_Q397_DENSE"]=(data/"derived"/("q397-"+dense+".gguf")).string();
            vars["STRIX_Q397_SCOPE"]=scope;
        }
    }
    if(args.has("--experimental-graphs")){
        auto graph=args.need("--experimental-graphs");require(one_of(graph,{"shared","per-width"}),"invalid graph setting");
        set("--spec-draft-n-max","6");vars["GGML_MS_DYN166"]="all";
        for(auto key:{"GGML_MS_BANK126","GGML_MS_ALIAS106","GGML_MS_TIME118"})vars[key]="1";
        if(graph=="per-width")vars["GGML_MS_WIDTH167"]="1";
    }
}
Text Launch::preview()const{
    if(pair)return Json{{"executable",binary.string()},{"argv",argv},{"env",vars}}.dump(2);
    Text s="Working directory: "+data.string()+"\n";
    if(engine=="laguna")s+="GLM sockets: "+sockets.string()+" link.sock control.sock\n";
    Words words={"env"};
    for(auto& [k,v]:vars)words.push_back(quote(k+"="+v));
    words.push_back(quote(binary.string()));
    for(auto& arg:argv)words.push_back(quote(arg));
    return s+join(words," ");
}
}
