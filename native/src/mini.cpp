#include "gguf.hpp"
namespace st {
constexpr View key="minimax-m3.attention.indexer.types";
Text indexers(Text data){
    require(data.size()>=24&&data.starts_with("GGUF")&&get<u32>(data,4)==3&&get<u64>(data,8)==0,"expected v3 metadata-only shard");
    auto n=get<u64>(data,16);
    require(n>5&&n<300&&data.find(key)==data.npos,"unexpected or already indexed header");
    put<u64>(data,16,n+1);
    put_text(data,key);append<u32>(data,9);append<u32>(data,4);append<u64>(data,60);
    for(int i=0;i<60;++i)append<u32>(data,1);
    return data;
}
fs::path stage_mini(const fs::path& data,const std::vector<fs::path>& files,View bytes){
    require(files.size()==5,"expected five target shards");
    auto parent=derived_dir(data,"derived"),out=parent/"mx31",first=out/files[0].filename();
    if(fs::symlink_status(out).type()==fs::file_type::not_found){
        TempDir tmp(parent,".m31-");
        write_new(tmp.path/first.filename(),bytes);
        for(size_t i=1;i<files.size();++i)fs::create_hard_link(files[i],tmp.path/files[i].filename());
        move_new(tmp.path,out);tmp.path.clear();
    }
    require(fs::is_directory(fs::symlink_status(out))&&fs::canonical(out)==out&&
            std::distance(fs::directory_iterator(out),fs::directory_iterator{})==5,"unexpected prepared directory");
    require(fs::is_regular_file(fs::symlink_status(first))&&read_file(first,bytes.size())==bytes,"prepared header changed");
    for(size_t i=1;i<files.size();++i){
        auto path=out/files[i].filename();
        require(fs::is_regular_file(fs::symlink_status(path))&&fs::equivalent(files[i],path),"prepared target changed");
    }
    return first;
}
fs::path make_mini(const fs::path& data){
    constexpr View sha="42bafae90287a6c2647eb161d9d4d1805ebf02fb66cf4a5af8293168375368f7";
    Weights m(mini,data,"target-only");
    require(m.sources.size()==5&&m.sources[0].digest==sha,"bad MiniMax manifest");
    std::vector<fs::path> paths;
    for(auto& f:m.sources){
        auto p=f.path();require(fs::canonical(p)==p,"linked shard");f.check(false);paths.push_back(p);
    }
    auto hdr=read_file(paths[0],9u<<20);
    require(sha256(hdr)==sha,"wrong MiniMax source header");
    auto converted=indexers(std::move(hdr));
    require(converted.size()==8243630&&sha256(converted)=="a4eb95316250353b8632a1bd0bba774df96c7531719e425b2a33dafaac361d4d","derived metadata mismatch");
    return stage_mini(data,paths,converted);
}
}
