#include "launch.hpp"
#include <net/if.h>
namespace st {
void Launch::check()const{
    private_file(data,true);
    require(fs::is_regular_file(binary)&&::access(binary.c_str(),X_OK)==0,"build the selected engine first");
    auto lib=[&](View name,View marker){
        require(read_file(binary.parent_path()/name,512u<<20).find(marker)!=Text::npos,"missing binary marker "+Text(marker));
    };
    if(!markers.empty()){
        auto image=read_file(binary,512u<<20);
        for(auto& marker:markers)require(image.find(marker)!=Text::npos,"missing engine patch "+marker);
    }
    if(args.has("--experimental-graphs")){
        lib("libllama-common.so.1","GGML_MS_DYN166");
        if(args.get("--experimental-graphs")=="per-width"){
            lib("libllama.so.1","GGML_MS_WIDTH167");lib("libggml-base.so.1","GGML_MS_WIDTH167");
        }
    }
    if(args.has("--minimax-graphs")){
        lib("libllama.so.1","GGML_MS_WIDTH167");lib("libggml-base.so.1","ggml_ms126_set");
    }
    auto variant=args.get("--q397-draft",args.get("--minimax-draft"));
    if(args.has("--q397-dense")||args.has("--q397-draft")||args.has("--q397-router")){
        lib("libllama.so.1","STRIX_Q397_DENSE");
        if(args.has("--q397-router")){
            lib("libllama.so.1","STRIX_Q397_ROUTER");
            pinned(data/"derived/q397-router.gguf",251663264,"89e17ae0159a7714889123b0fdd9d1f5fd8521fb63e6b4a28ca07e8ee53225f5");
        }
        if(variant=="q8_0")pinned(data/"derived/q397-q8-draft.gguf",3298812352,"af22e173b0dcebdcea21373ee01d3c82c3e09b2feab1fff867da56059fe6a0e5");
        auto dense=args.get("--q397-dense");
        if(dense=="q4_0")pinned(data/"derived/q397-q4_0.gguf",4282152448,"bc43d6f2c3c24c5c38fdabf8bc562561c3339da0bc5effdfdca8887f77b468a9");
        if(dense=="q5_0")pinned(data/"derived/q397-q5_0.gguf",5233735168,"0e03131ca0ad4aa41463e5029297aee2dcc318013a7b76c4c7261d5fac8e00f4");
    }
    const bool card=model==glm54&&role.starts_with("rpc");
    if(model==glm54){
        variant=glm54_inputs(args);
        lib("libggml-rpc.so","STRIX_TP_NET_INTERFACE");
        if(card&&vars.contains("STRIX_REDUCE_FRAMES"))lib("libggml-rpc.so","STRIX_REDUCE_FRAMES");
        if(card&&vars.contains("GGML_MS_CHUNK147"))lib("libggml-rpc.so","GGML_MS_CHUNK147");
        if(card&&vars.contains("STRIX_EXPERT_TWINS"))lib("libggml-vulkan.so","STRIX_EXPERT_TWINS");
        if(card&&vars.contains("GGML_MS_TILE142"))lib("libggml-vulkan.so","GGML_MS_TILE142");
        if(card&&vars.contains("STRIX_EXPERT_TILES"))lib("libggml-vulkan.so","STRIX_EXPERT_TILES");
        if(!card){
            if(vars.contains("STRIX_WEAVE"))lib("libllama-common.so.1","STRIX_WEAVE mode");
            if(vars.contains("STRIX_SPLICE"))lib("libllama-common.so.1",
                    args.get("--glm54-edit","off").starts_with("sampled")?"STRIX_SPLICE sampled":
                    args.get("--glm54-edit","off").starts_with("growing")?"STRIX_SPLICE growing":"STRIX_SPLICE ready");
            if(vars.contains("STRIX_PAIRED_UPLOAD"))lib("libggml-base.so.1","STRIX_PAIRED_UPLOAD");
            lib("libllama.so.1",args.get("--glm54-upload","serial")=="original"?"STATION_DIO_LANES":"STATION_WHOLE");
            for(auto key:{"STRIX_LOOP_MASK","STRIX_LOOP_TAIL","STRIX_LOOP_FULL_RANGE","GGML_MS_LOOP82"})
                lib("libllama.so.1",key);
            if(variant.ends_with("-dflash2"))
                pinned(data/"derived/glm54-dflash2.gguf",1132707904,"164c97ae27e5a090dc460e24dc0765b46d315f212a130a5a63dee7fb58d530ed");
        }
    }else if(role.starts_with("rpc"))variant="target-only";
    // The coordinator streams shards directly to the two RPC GPUs.
    // The second host does not need a local copy. Keep transport checks on both.
    Weights inputs(model,data,variant);
    if(!card)inputs.validate(false);
    if(model==mini&&role=="http"){
        auto it=std::find(argv.begin(),argv.end(),"--model");
        require(it!=argv.end()&&it+1!=argv.end()&&it[1]==inputs.paths.at("model").string(),"unexpected MiniMax input");
        require(make_mini(data)==inputs.paths.at("model"),"unexpected prepared shard");
    }
    if(!card&&(model!=mini||role=="http")){
        for(auto& [key,v]:inputs.paths)require(model==muse?fs::is_directory(v):fs::is_regular_file(v),"missing derived input for "+key);
    }
    require(fs::is_directory(fs::path("/sys/class/infiniband")/rail),"RDMA device not found");
    if(engine=="laguna")return;
    auto conf=data/"conf";private_file(conf,true);
    if(engine.starts_with("llama-")){
        require(::if_nametoindex(args.need("--nic").c_str())!=0,"missing TLS interface");
        private_file(conf/"host.key",false);
        auto cert=[&](View name){
            auto p=conf/name;require(fs::is_regular_file(fs::symlink_status(p))&&fs::file_size(p)>0,"missing certificate");
            return read_file(p,1u<<20);
        };
        require(cert("host.pem")!=cert("peer.pem"),"distinct identities required");
    }else{
        private_file(conf/"tp.token",false);require(fs::file_size(conf/"tp.token")==64,"expected 64 bytes in conf/tp.token");
    }
}
[[noreturn]] void Launch::exec(){
    check();
    std::vector<Fd> keep;
    if(engine=="laguna")keep=channels(sockets,role,vars);
    for(auto key:{"HOME","PATH","LANG","LC_ALL","XDG_RUNTIME_DIR","XDG_CACHE_HOME","VK_DRIVER_FILES",
                  "VK_ICD_FILENAMES","ROCM_PATH","HIP_PATH","TMPDIR"}){
        if(auto v=std::getenv(key))vars.try_emplace(key,v);
    }
    Words values;for(auto& [k,v]:vars)values.push_back(k+"="+v);
    auto pointers=[](Words& items){
        std::vector<char*> list;
        for(auto& v:items){require(v.find('\0')==Text::npos,"invalid parameter");list.push_back(v.data());}
        list.push_back(nullptr);return list;
    };
    argv.insert(argv.begin(),binary.string());auto argsv=pointers(argv),environment=pointers(values);
    syscheck(!::chdir(data.c_str()),"switch to private data directory");
    ::execve(binary.c_str(),argsv.data(),environment.data());
    throw std::system_error(errno,std::generic_category(),"launch engine");
}
}
