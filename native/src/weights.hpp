#pragma once
#include "common.hpp"
namespace st {
inline constexpr View big="qwen35-397b-a17b",mini="minimax-m31-flash",deep="deepseek-v41-flash",
    glm="glm53-flash",glm54="glm54-pair",q4="qwen4-35b-a3b",uncensored="qwen4-35b-a3b-uncensored",
    fast="qwen38-flash-next-q2",muse="muse-glimmer-15-30b";
struct Item{
    Text name,repo,revision,digest;
    fs::path directory;
    u64 size;
    bool blob;
    fs::path path()const{return directory/name;}
    void check(bool full)const;
};
struct Weights{
    fs::path dir;
    std::map<Text,fs::path> paths;
    std::vector<Item> sources;
    u64 size=0;
    Weights(View model,const fs::path& data,View variant={});
    void validate(bool full)const{for(const auto& item:sources)item.check(full);}
};
Text glm54_inputs(const Args& args);
bool relative_name(View s);
bool is_hash(View s,size_t length);
fs::path model_dir(View model);
fs::path derived_dir(const fs::path& p,View relative);
Fd pinned(const fs::path& file,u64 size,View digest);
fs::path make_mini(const fs::path& data);
void make_dblaze(const fs::path& data);
void make_draft(const fs::path& data,View variant);
void convert_q2(View action,const fs::path& data,const fs::path& build);
}
