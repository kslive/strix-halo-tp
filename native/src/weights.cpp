#include "weights.hpp"
namespace st {
bool relative_name(View s){
    if(s.empty()||(!std::isalnum(static_cast<unsigned char>(s.front()))&&s.front()!='_'))return false;
    if(s.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_./+-")!=s.npos)return false;
    for(;;){
        auto slash=s.find('/');if(one_of(s.substr(0,slash),{"",".",".."}))return false;
        if(slash==s.npos)return true;
        s.remove_prefix(slash+1);
    }
}
bool is_hash(View s,size_t length){return s.size()==length&&s.find_first_not_of("0123456789abcdef")==s.npos;}
fs::path model_dir(View model){
    require(identifier(model),"invalid model name");
    auto d=root()/"models"/model;
    require(fs::is_regular_file(d/"weights.json"),"unknown model");return d;
}
Text glm54_inputs(const Args& args){
    auto set=args.get("--glm54-set","iq1-m"),width=args.get("--glm54-draft","0");
    require(one_of(set,{"iq1-m","loop-iq2"}),"invalid GLM 5.4 checkpoint");
    require(width.size()==1&&width[0]>='0'&&width[0]<='7',"GLM 5.4 draft width must be 0 to 7");
    if(width!="0")set+="-dflash2";
    return set;
}
Weights::Weights(View model,const fs::path& data,View variant):dir(model_dir(model)){
    auto db=json(dir/"weights.json");
    if(model==glm54){
        require(one_of(variant,{"","iq1-m","iq1-m-dflash2","loop-iq2","loop-iq2-dflash2"}),"invalid GLM 5.4 input");
        if(variant.starts_with("loop-iq2"))db=json(dir/"loop-iq2.json");
        if(variant.ends_with("-dflash2"))db["draft"]=json(dir/"dflash2.json");
    }else if(!variant.empty()){
        if(model==mini&&variant=="dflash2")db["draft"]=json(dir/"dflash2.json");
        else if(model==big&&variant=="q8_0")db["draft"]=json(dir/"q8.json");
        else if((model==mini||model==big)&&variant=="target-only")db.erase("draft");
        else require((model==mini&&variant=="dspark")||(model==big&&variant=="q4_k_m"),"unsupported draft");
    }
    require(db.contains("model"),"missing base weights");
    std::set<fs::path> seen;
    for(const auto& [role,part]:db.items()){
        Text folder=str(part.at("directory"));
        require(relative_name(folder)&&part.at("files").is_array()&&!part.at("files").empty(),"bad manifest group");
        fs::path base=data/"large"/folder;
        for(auto& row:part.at("files")){
            bool blob=row.contains("git_blob");
            require(blob!=row.contains("sha256"),"ambiguous checksum");
            Item f{str(row.at("path")),str(row.at("repo")),str(row.at("revision")),str(row.at(blob?"git_blob":"sha256")),
                   base,count(row.at("size")),blob};
            require(relative_name(f.name)&&relative_name(f.repo)&&std::count(f.repo.begin(),f.repo.end(),'/')==1&&
                    is_hash(f.revision,40)&&is_hash(f.digest,blob?40:64)&&f.size&&seen.insert(f.path()).second,"invalid or duplicate input");
            size=add(size,f.size);
            sources.push_back(f);
            if(paths.contains(role))continue;
            auto path=f.path();
            if(model==muse)path=base;
            else if(model==mini&&role=="model")path=data/"derived/mx31"/path.filename();
            else if(model==fast&&role=="model")path=data/"derived/fast"/path.filename();
            else if(model==big&&role=="draft")path=data/"derived"/(variant=="q8_0"?"q397-q8-draft.gguf":"q397-standalone.gguf");
            else if(model==glm54&&role=="draft")path=data/"derived/glm54-dflash2.gguf";
            paths.emplace(role,path);
        }
    }
    if(model==q4)paths["tool_draft"]=data/"derived/db4/DBlazeFT-Qwen4-Q4_K_M.gguf";
}
void Item::check(bool full)const{
    Fd f(::open(path().c_str(),O_RDONLY|O_CLOEXEC));
    require(f.size()==size,"size mismatch for "+name);
    if(full)require(file_hash(f.get(),0,blob?std::optional<u64>(size):std::nullopt)==digest,"file checksum mismatch");
}
fs::path derived_dir(const fs::path& p,View relative){
    require(fs::canonical(p)==p&&fs::is_directory(p),"unlinked data root required");
    auto dir=p;
    for(const auto& part:fs::path(relative)){
        require(identifier(part.string()),"invalid directory component");
        dir/=part;
        if(::mkdir(dir.c_str(),0700))syscheck(errno==EEXIST,"create output folder");
        require(fs::is_directory(fs::symlink_status(dir))&&fs::canonical(dir)==dir,"linked output directory");
    }
    return dir;
}
Fd pinned(const fs::path& file,u64 size,View digest){
    require(fs::canonical(file)==file&&fs::is_regular_file(fs::symlink_status(file)),"linked input");
    Fd f(::open(file.c_str(),O_RDONLY|O_NOFOLLOW|O_CLOEXEC));
    require(f.size()==size&&file_hash(f.get())==digest,"pin mismatch for "+file.filename().string());return f;
}
}
