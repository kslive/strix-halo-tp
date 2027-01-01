// Check the source pin and every overlay before fetching. Never reuse an output tree.
#include "weights.hpp"
#include "before.hpp"
#include "branch_prepare.hpp"
#include <sys/wait.h>
using namespace st;
namespace {
Words layers(const Json& db,const Text& name){
    require(identifier(name)&&db.contains(name),"unknown engine");
    const auto& pin=db.at(name);
    auto url=str(pin.at("upstream")),commit=str(pin.at("commit"));
    constexpr View origin="https://github.com/";
    require(url.starts_with(origin)&&is_hash(commit,40),"invalid source pin");
    auto slug=View(url).substr(origin.size());auto slash=slug.find('/');
    require(slash!=slug.npos&&identifier(slug.substr(0,slash))&&identifier(slug.substr(slash+1)),"unexpected upstream");
    Words ids;
    if(pin.contains("base"))ids.push_back(str(pin.at("base")));
    ids.push_back(name);
    Words out;
    for(const auto& id:ids){
        const auto& p=db.at(id);
        require(p.at("upstream")==url&&p.at("commit")==commit,"overlay for a different source");
        auto rel=str(p.at("patch"));
        require(relative_name(rel)&&rel.starts_with("engines/"),"invalid patch path");
        auto file=root()/rel;
        require(fs::canonical(file)==file&&fs::is_regular_file(file)&&file_hash(file)==str(p.at("sha256")),"bad patch or digest for "+id);
        out.push_back(file.string());
    }
    return out;
}
Text git(const fs::path& path,const Words& command){
    Words args={"git","-c","core.hooksPath=/dev/null","-c","protocol.ext.allow=never"};
    args.insert(args.end(),command.begin(),command.end());
    std::vector<char*> argv;
    for(auto& v:args)argv.push_back(v.data());
    argv.push_back(nullptr);
    int fds[2];syscheck(!::pipe(fds),"pipe");Fd in(fds[0]);
    auto pid=::fork();
    if(pid==0){
        if(::chdir(path.c_str())||::dup2(fds[1],STDOUT_FILENO)<0)_exit(126);
        ::close(fds[1]);::close(fds[0]);
        for(auto name:{"GIT_DIR","GIT_WORK_TREE","GIT_INDEX_FILE","GIT_CONFIG","GIT_TEMPLATE_DIR","GIT_CONFIG_COUNT"})::unsetenv(name);
        ::setenv("GIT_CONFIG_NOSYSTEM","1",1);::setenv("GIT_CONFIG_GLOBAL","/dev/null",1);
        ::setenv("GIT_TERMINAL_PROMPT","0",1);::setenv("GIT_LFS_SKIP_SMUDGE","1",1);
        ::execvp("git",argv.data());_exit(127);
    }
    ::close(fds[1]);syscheck(pid>0,"start git");
    Text s;char buf[4096];
    for(;;){
        auto n=::read(in.get(),buf,sizeof buf);
        if(n<0&&errno==EINTR)continue;
        if(n<=0)break;
        if(s.size()<65536)s.append(buf,static_cast<size_t>(n));
    }
    int status=0;pid_t done;
    do{done=::waitpid(pid,&status,0);}while(done<0&&errno==EINTR);
    require(done==pid&&WIFEXITED(status)&&WEXITSTATUS(status)==0,"git "+command.front()+" failed");
    return Text(trim(s));
}
void prepare(const Json& db,const Text& name,const fs::path& parent,const Text& mirror,bool check){
    auto files=layers(db,name);
    const auto& pin=db.at(name);
    auto commit=str(pin.at("commit"));
    if(check){std::cout<<name<<"  "<<commit<<"  verified "<<files.size()<<" patch layers\n";return;}
    fs::create_directories(parent);
    auto out=parent/name;
    require(fs::symlink_status(out).type()==fs::file_type::not_found,"choose a new output directory");
    TempDir tmp(parent,".checkout-");
    Text source="origin";
    if(!mirror.empty()){
        auto home=fs::canonical(mirror);auto local=fs::canonical(home/name);
        require(local.parent_path()==home&&fs::is_directory(local),"invalid local mirror");source=local.string();
    }
    auto run=[&](const Words& op){return git(tmp.path,op);};
    run({"init","--quiet"});run({"remote","add","origin",str(pin.at("upstream"))});
    run({"fetch","--quiet","--depth=1","--no-tags",source,commit});
    run({"checkout","--quiet","--detach","FETCH_HEAD"});
    require(run({"rev-parse","HEAD"})==commit,"source commit mismatch");
    for(auto& patch:files){
        run({"apply","--check","--whitespace=nowarn",patch});run({"apply","--whitespace=nowarn",patch});
        run({"apply","--check","--reverse","--whitespace=nowarn",patch});
    }
    move_new(tmp.path,out);tmp.path.clear();
    std::cout<<name<<"  "<<commit<<"  patched\n";
}
void profile(const Json& db,const Args& args){
    const auto& id=args.need("--profile");
    require(args.positional.empty(),"choose one profile or supply engine names");
    auto index=json(root()/"experiments/verified-drafts/profiles.json");
    auto recipe=verified_profile::parse(index,id,root());
    if(args.has("--defer-short-turns")){
        require(!args.has("--through") && !args.has("--before") && !args.has("--defer-short-forks"),
                "use the full profile for short-turn deferral");
        verified_profile::defer_short_turns(recipe,id,root());
    }
    if(args.has("--defer-short-forks")){
        require(!args.has("--through") && !args.has("--before"),
                "use the full profile for short-fork deferral");
        verified_profile::defer_short_forks(recipe,id,root());
    }
    std::optional<verified_profile::Boundary> cut;
    const auto through=args.has("--through");
    require(!through || !args.has("--before"),"choose one experiment boundary");
    const auto flag=through?"--through":"--before";
    const auto direction=through?"through ":"before ";
    if(args.has(flag))
        cut=verified_profile::boundary(recipe,root(),args.need(flag),through);
    size_t steps=0,files=0;
    for(auto& tree:recipe){
        layers(db,tree.engine);
        steps+=tree.steps.size();
        files+=tree.outputs.size();
    }
    if(args.has("--check")){
        if(cut)std::cout<<direction<<args.need(flag)<<" in "<<cut->engine<<"\n";
        std::cout<<id<<"  "<<steps<<" inputs verified, "<<files<<" expected outputs\n";
        return;
    }
    auto dest=absolute_path(args.need("--out"));
    require(fs::symlink_status(dest).type()==fs::file_type::not_found,"choose a new output directory");
    fs::create_directories(dest.parent_path());
    TempDir tmp(dest.parent_path(),".profile-");
    for(auto& tree:recipe){
        prepare(db,tree.engine,tmp.path,args.get("--mirror"),false);
        auto dir=tmp.path/tree.engine;
        auto run=[&](const Words& op){git(dir,op);};
        if(cut && tree.engine==cut->engine && cut->index<tree.steps.size())
            verified_profile::prepare_before(tree,dir,cut->index,run);
        else
            verified_profile::apply(tree,dir,run);
    }
    move_new(tmp.path,dest);tmp.path.clear();
    std::cout<<id<<"  "<<files<<" verified outputs";
    if(cut)std::cout<<", verified state "<<direction<<args.need(flag);
    std::cout<<"\n";
}
}
int main(int argc,char** argv){return command([&]{
    Args a({argv+1,argv+argc},{"--out","--mirror","--profile","--before","--through"},{"--help","--check","--defer-short-forks","--defer-short-turns"});
    if(a.has("--help")){std::cout<<"prepare [--out DIR] [--mirror DIR] [--check] ENGINE ...\nprepare --profile ID [--before EXPERIMENT | --through EXPERIMENT | --defer-short-forks | --defer-short-turns] [--mirror DIR] (--out NEW_DIR | --check)\n";return;}
    auto db=json(root()/"engines/lock.json");
    if(a.has("--profile")){profile(db,a);return;}
    require(!a.has("--defer-short-turns"),"short-turn deferral requires a measured Flash profile");
    require(!a.has("--defer-short-forks"),"short-fork deferral requires --profile glimmer-pair");
    require(!a.has("--before") && !a.has("--through"),"experiment selection requires --profile");
    if(a.has("--check")&&a.positional.empty())a.positional=keys(db);
    require(!a.positional.empty(),"supply engine names");
    auto out=a.has("--out")?absolute_path(a.need("--out")):root()/"work";
    std::set<Text> seen;
    for(auto& name:a.positional){require(seen.insert(name).second,"repeated engine");layers(db,name);}
    for(auto& name:a.positional)prepare(db,name,out,a.get("--mirror"),a.has("--check"));
});}
