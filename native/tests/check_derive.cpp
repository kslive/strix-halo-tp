#include "gguf.hpp"
using namespace st;
namespace {
Text header(u64 n,u64 k){
    Text s="GGUF";append<u32>(s,3);append(s,n);append(s,k);return s;
}
Text fixture(){
    auto s=header(1,2);
    put_text(s,"general.architecture");append<u32>(s,8);put_text(s,"dflash");
    put_text(s,"layers");append<u32>(s,9);append<u32>(s,4);append<u64>(s,3);
    for(u32 n:{1,2,3})append<u32>(s,n);
    put_text(s,"test.weight");append<u32>(s,2);append<u64>(s,2);append<u64>(s,4);
    append<u32>(s,0);append<u64>(s,0);s.resize(aligned(s.size()),0);
    return s+Text(32,'z');
}
void descriptors(const fs::path& dir){
    size_t n=0;
    auto read=[&](View bytes){
        auto path=dir/std::to_string(++n);write_new(path,bytes);
        return Header(Fd(::open(path.c_str(),O_RDONLY)));
    };
    auto bytes=fixture();auto h=read(bytes);
    require(h.tensors.size()==1&&h.tensors[0].dims==std::vector<u64>({2,4})&&h.fields.size()==2,"tensor descriptor");
    auto extended=add_feature(h);
    auto h2=read(extended+bytes.substr(h.bytes.size()));
    require(h2.fields.size()==3&&str(h2.fields.at("dflash.target_feature"))=="hc_mixed"&&
            h2.tensors[0].offset==0&&h2.tensors[0].name=="test.weight","draft metadata");
    rejects([&]{add_feature(h2);});
    for(size_t m=0;m<=h.bytes.size();m+=7)rejects([&]{read(View(bytes).substr(0,m));});
    for(auto offset:{1u,32u}){
        auto bad=bytes;put<u64>(bad,h.tensors[0].position+4,offset);rejects([&]{read(bad);});
    }
    auto dup=header(0,2);for(int i=0;i<2;++i){put_text(dup,"dup");append<u32>(dup,0);dup+='a';}
    rejects([&]{read(dup);});rejects([&]{read(header(UINT64_MAX,0));});
    auto draft=header(69,0)+Text(7,0);auto ext=extend_draft(draft,512);
    require(ext.size()%32==0&&get<u64>(ext,8)==71&&ext.find("token_embd.weight")!=ext.npos,"draft descriptors");
    draft.back()=1;rejects([&]{extend_draft(draft,512);});
}
void miniature(const fs::path& dir){
    auto src=header(0,6);auto data=indexers(src);
    require(get<u64>(data,16)==7&&get<u32>(data,data.size()-4)==1,"indexer metadata");
    rejects([&]{indexers(data);});rejects([]{indexers(header(1,6));});
    std::vector<fs::path> shards;
    for(int i=0;i<5;++i){
        auto path=dir/("test-"+std::to_string(i)+".gguf");write_new(path,src);shards.push_back(path);
    }
    auto first=stage_mini(dir,shards,data);
    require(read_file(first)==data&&read_file(shards[0])==src&&!fs::equivalent(first,shards[0]),"original metadata changed");
    require(stage_mini(dir,shards,data)==first,"idempotence");
    auto last=first.parent_path()/shards.back().filename();
    require(fs::equivalent(shards.back(),last),"avoid a second copy of data shards");
    fs::remove(last);fs::create_symlink(shards.back(),last);
    rejects([&]{stage_mini(dir,shards,data);});
}
}
int main(){return command([]{
    TempDir tmp(fs::temp_directory_path());auto dir=fs::canonical(tmp.path);
    descriptors(dir);miniature(dir);
    require(q2_target("blk.0.ffn_gate_exps.weight",42)==42&&q2_target("blk.0.attn_q.weight",2)==8&&
            q2_target("blk.0.ssm_beta.weight",1)==0&&q2_target("per_layer_token_embd.weight",20)==20,"quantization mapping");
    rejects([]{q2_target("blk.0.ffn_gate_exps.weight",8);});rejects([]{q2_target("unknown",8);});
    rejects([]{q2_target("per_layer_token_embd.weight",0);});rejects([]{get<u64>("short",0);});
});}
