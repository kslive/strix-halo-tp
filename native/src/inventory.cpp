// Optional header-only verification of the five already verified GGUF shards.
#include "lab.hpp"
#include "gguf.hpp"
namespace st::lab {
namespace {
Text category(View name){
    if(name=="output.weight")return "output head";
    if(name=="token_embd.weight")return "embedding";
    if(name.starts_with("indexer."))return "indexer";
    if(name.find("_exps.")!=name.npos)return "routed experts";
    if(name.find("_shexp.")!=name.npos)return "shared experts";
    if(one_of(name,{"attn_k.weight","attn_q.weight","attn_v.weight","attn_output.weight"}))return "attention";
    if(name=="ffn_gate_inp.weight")return "router";
    if(one_of(name,{"ffn_gate.weight","ffn_down.weight","ffn_up.weight"}))return "dense FFN";
    if(name.ends_with("_norm.weight")||name.ends_with(".bias"))return "norm and bias";
    fail("unclassified tensor: "+Text(name));
}
using Key=std::tuple<Text,u64,std::vector<u64>>;
using Inventory=std::map<Key,u64>;
Inventory inventory(const fs::path& dir){
    Inventory out;
    std::set<Text> names;
    for(unsigned i=1;i<=5;i++){
        auto file=dir/("MiniMax-M3.1-Flash-UD-IQ3_S-0000"+std::to_string(i)+"-of-00005.gguf");
        Header h{Fd(::open(file.c_str(),O_RDONLY|O_CLOEXEC))};
        require(h.tensors.size()<=1191&&h.end<=(64u<<20),"unexpected shard");
        for(auto& t:h.tensors){
            require(names.insert(t.name).second,"repeated tensor across shards");
            Text key=t.name;
            if(key.starts_with("blk.")){
                auto dot=key.find('.',4);require(dot!=key.npos,"unexpected block name");
                integer(View(key).substr(4,dot-4),59);key.erase(0,dot+1);
            }
            ++out[{key,t.type,t.dims}];
        }
    }
    return out;
}
struct Volume{u64 total=0,selected=0;};
}
void footprint(const Json& manifest,const fs::path& dir,std::ostream& out){
    auto& metadata=manifest.at("metadata");
    auto count_all=num(metadata,"minimax-m3.expert_count"),active=num(metadata,"minimax-m3.expert_used_count");
    require(count_all==128&&active==4,"unexpected expert count");
    std::map<u64,std::pair<u64,u64>> formats;
    for(auto& row:manifest.at("formats")){
        length(row,4);
        u64 bytes=count(row[2]),width=count(row[3]);
        require(bytes&&width&&formats.emplace(count(row[0]),std::make_pair(bytes,width)).second,"invalid GGUF format");
    }
    Inventory expected;
    std::map<Text,Volume> by_group;
    u64 tensors=0,changed=0,converted=0,all=0,chosen=0;
    for(auto& row:manifest.at("shapes")){
        require(row.is_array()&&row.size()>=4&&row.size()<=7,"invalid tensor rank");
        auto key=str(row[0]),group=category(key);
        u64 type=count(row[1]),copies=count(row.back());
        auto [bytes,width]=formats.at(type);
        std::vector<u64> dims;
        u64 n=1;
        for(size_t j=2;j+1<row.size();j++){
            auto dim=count(row[j]);require(dim,"zero dimension");n=mul(n,dim);dims.push_back(dim);
        }
        require(copies&&dims.front()%width==0&&expected.emplace(Key{key,type,dims},copies).second,"duplicate shape or bad block");
        auto size=mul(mul(n/width,bytes),copies);
        auto& v=by_group[group];
        tensors=add(tensors,copies);v.total=add(v.total,size);all=add(all,size);
        if(group=="routed experts"){
            require(dims.back()==count_all&&size%count_all==0,"unexpected expert layout");
            size=mul(size/count_all,active);
        }else if(group=="embedding")size/=dims.at(1);
        chosen=add(chosen,size);v.selected=add(v.selected,size);
        if(type==14&&one_of(group,{"dense FFN","shared experts","attention"})){
            changed=add(changed,copies);converted=add(converted,size);
        }
    }
    require(tensors==1191&&all==175442135040ULL&&changed==411&&converted==8211087360ULL,"tensor count or payload");
    if(!dir.empty()){
        require(inventory(dir)==expected,"GGUF tensor inventory differs");
        out<<"Verified tensor inventory for all five shards\n";
    }
    std::vector<std::pair<Text,Volume>> sorted(by_group.begin(),by_group.end());
    std::stable_sort(sorted.begin(),sorted.end(),[](auto& a,auto& b){return a.second.selected>b.second.selected;});
    for(auto& [key,v]:sorted)
        out<<std::left<<std::setw(16)<<key<<std::right<<std::setw(16)<<v.total<<" total bytes  "
           <<std::setw(15)<<v.selected<<" selected bytes\n";
    out<<"All tensors "<<all<<" bytes\nSelected payload "<<chosen<<" bytes\n"
       <<changed<<" matrices, Q6_K "<<converted<<" bytes, Q4_0 "<<converted/210*8*18<<" bytes\n"
       <<"One embedding row, all indexers, four experts per routed layer. "
       <<"Excludes cache, activations, replication, memory reuse and speculative batches.\n";
}
}
