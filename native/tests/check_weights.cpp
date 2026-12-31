#include "weights.hpp"
using namespace st;
int main(){return command([]{
    for(View s:{"../name","/foo","dir//foo","dir/../x","file name","file/$name","-n","x\\y","a/./bad","a/",""})require(!relative_name(s),"unsafe path");
    require(relative_name("file/4.0+draft.gguf")&&!identifier("../engine"),"valid path");
    size_t n=0;
    for(auto& d:fs::directory_iterator(root()/"models")){
        if(!fs::exists(d.path()/"weights.json"))continue;
        auto name=d.path().filename().string();Weights w(name,"/test");
        require(!w.sources.empty()&&w.paths.at("model").string().starts_with("/test/"),"model path");
        if(name==deep)require(w.size==340688805085&&w.sources.size()==9,"DeepSeek manifest");
        if(name==muse)for(auto& [key,p]:w.paths)require(!p.string().ends_with(".safetensors"),"expected model folder");
        ++n;
    }
    require(n==11,"update the coverage matrix when adding a model");
    for(auto id:{mini,big}){
        auto w=Weights(id,"/test","target-only");
        require(!w.paths.contains("draft")&&w.sources.size()==5,"RPC source list");
    }
    require(Weights(big,"/test","q8_0").paths.at("draft").filename()=="q397-q8-draft.gguf","q8 path");
    require(Weights(mini,"/test","dflash2").paths.at("draft")!=Weights(mini,"/test","dspark").paths.at("draft"),"draft variant");
    rejects([]{Weights w(big,"/test","dflash2");});rejects([]{Weights w("../bad","/test");});
    TempDir d(fs::temp_directory_path());write_new(d.path/"test","a");
    Item item{"test","sample/repo",Text(40,'0'),sha256("a"),d.path,1,false};item.check(true);
    item.digest=sha256("b");rejects([&]{item.check(true);});item.size=2;rejects([&]{item.check(false);});
    auto folder=fs::canonical(d.path),file=folder/"test";
    pinned(file,1,sha256("a"));
    rejects([&]{pinned(file,1,sha256("b"));});rejects([&]{pinned(file,2,sha256("a"));});
    fs::create_symlink(file,folder/"fake");
    rejects([&]{pinned(folder/"fake",1,sha256("a"));});rejects([&]{pinned(folder/"absent",1,sha256("a"));});
    auto dest=derived_dir(fs::canonical(d.path),"derived/test");
    fs::create_directory_symlink(dest,d.path/"link");
    rejects([&]{derived_dir(fs::canonical(d.path),"link/escape");});
});}
