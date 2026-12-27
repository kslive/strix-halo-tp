#include "gguf.hpp"
namespace st {
namespace {
void finish(const fs::path& path,const fs::path& out,const Fd& data,View checksum){
    data.sync();require(file_hash(data.get())==checksum,"converted output differs from measured file");
    move_new(path,out);
    std::cout<<"verified "<<out.filename().string()<<" "<<data.size()<<" bytes\n";
}
struct Extra{View name;u32 type;u64 offset,size;};
constexpr std::array<Extra,2> extra={{{"output.weight",14,0,834355200},{"token_embd.weight",8,834371584,1080688640}}};
}
Text add_feature(const Header& h){
    require(!h.fields.contains("dflash.target_feature"),"feature already defined");
    Text data=h.bytes.substr(0,16);append<u64>(data,h.fields.size()+1);
    put_text(data,"dflash.target_feature");append<u32>(data,8);put_text(data,"hc_mixed");
    data.append(h.bytes,24,h.end-24);data.resize(aligned(data.size()),0);
    return data;
}
void make_dblaze(const fs::path& data){
    auto src=pinned(data/"large/db4/DBlaze-FT-Qwen4-35B-A3B-q4_k_m.gguf",240358144,
                    "0089733ebf50360f4fa25348019d5408300bfe17fa53ab07659d7f93c9575792");
    Header h(src);
    const auto& d=h.fields;
    require(h.tensors.size()==81&&str(d.at("general.architecture"))=="dflash"&&d.at("dflash.target_layers")==Json::array({20,24,28,32,36})&&
            d.at("dflash.context_length")==1048576&&d.at("tokenizer.ggml.mask_token_id")==248077&&
            d.at("dflash.attention.causal").get<bool>()&&str(d.at("dflash.target_feature_tap"))=="attn_input"&&d.at("dflash.logit_scale")==1,"wrong DBlaze architecture");
    auto bytes=add_feature(h);
    auto dir=derived_dir(data,"derived/db4"),out=dir/"DBlazeFT-Qwen4-Q4_K_M.gguf";
    require(!fs::exists(fs::symlink_status(out)),"output exists");
    TempDir tmp(dir);auto part=tmp.path/"ready";
    Fd f(::open(part.c_str(),O_CREAT|O_EXCL|O_RDWR|O_CLOEXEC,0600));
    f.write(bytes);copy_exact(src,h.bytes.size(),src.size()-h.bytes.size(),f);
    Header check(f);
    require(check.bytes==bytes&&check.fields.size()==d.size()+1&&str(check.fields.at("dflash.target_feature"))=="hc_mixed"&&
            check.tensors.size()==h.tensors.size()&&file_hash(f.get(),bytes.size())==file_hash(src.get(),h.bytes.size()),"DBlaze payload differs");
    for(size_t i=0;i<h.tensors.size();++i){
        auto& a=h.tensors[i];auto& b=check.tensors[i];
        require(a.name==b.name&&a.dims==b.dims&&a.type==b.type&&a.offset==b.offset,"tensor descriptor changed");
    }
    finish(part,out,f,"d48d6c0e9017f06154c803cd8c03704c7919f0f9a4849f8823f40896f913af72");
}
Text extend_draft(Text h,u64 n){
    require(h.size()>=24&&h.starts_with("GGUF")&&get<u32>(h,4)==3&&get<u64>(h,8)==69&&h.ends_with(Text(7,0)),"unexpected Qwen draft header");
    h.resize(h.size()-7);put<u64>(h,8,71);
    for(auto& t:extra){
        put_text(h,t.name);append<u32>(h,2);append<u64>(h,4096);append<u64>(h,248320);
        append<u32>(h,t.type);append<u64>(h,n);n=add(n,t.size);
    }
    h.resize(aligned(h.size()),0);return h;
}
void make_draft(const fs::path& data,View variant){
    require(one_of(variant,{"q8_0","q4_k_m"}),"expected q4_k_m or q8_0");
    bool q8=variant=="q8_0";
    auto out=Weights(big,data,variant).paths.at("draft");
    auto dir=derived_dir(data,"derived");require(!fs::exists(fs::symlink_status(out)),"draft output already exists");
    auto drafter=pinned(data/"large/df397"/(q8?"Qwen3.5-397B-A17B-DFlash-Q8_0.gguf":"Qwen3.5-397B-A17B-DFlash-Q4_K_M.gguf"),
        q8?1383768384:765960512,q8?"8e62fe5f759646fa0d3d693b9c99793090791f2b66b4328af047ed013e3cd270":"7594a92f273578b535f28933373b86f594cebd4ed801f5e8bddc1df08d5c2033");
    auto base=pinned(data/"large/qw397/UD-IQ4_XS/Qwen3.5-397B-A17B-UD-IQ4_XS-00002-of-00005.gguf",48989443648,
                   "6949311b811b994474c0322ddbdbc4c7b46ffe54dd4c4266d7fb1decb11313aa");
    constexpr u64 start=10946880;
    Text h(start,0);drafter.read(h.data(),start);
    TempDir tmp(dir);auto part=tmp.path/"ready";
    Fd f(::open(part.c_str(),O_CREAT|O_EXCL|O_RDWR|O_CLOEXEC,0600));
    f.write(extend_draft(std::move(h),drafter.size()-start));
    copy_exact(drafter,start,drafter.size()-start,f);
    for(auto& t:extra)copy_exact(base,17984+t.offset,t.size,f);
    finish(part,out,f,q8?"af22e173b0dcebdcea21373ee01d3c82c3e09b2feab1fff867da56059fe6a0e5":"97facd26f4d7d738889b6bdf0c1dcf11738cbf1af79e3d1501b2cb643c4c4316");
}
}
