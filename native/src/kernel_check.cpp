// Local build driver. Use only a trusted Ninja tree. Commands run as argv, never via a shell.
#include "lab.hpp"
#include <sys/wait.h>

namespace st::lab {
namespace {
Text execute(const fs::path& cwd,Words args,const Env& extra={}){
    require(!args.empty()&&!args[0].empty(),"empty command");
    std::vector<char*> argv;
    for(auto& a:args)argv.push_back(a.data());
    argv.push_back(nullptr);
    int fds[2];syscheck(!::pipe(fds),"pipe");Fd in(fds[0]);
    auto pid=::fork();
    if(pid==0){
        if(::chdir(cwd.c_str())||::dup2(fds[1],STDOUT_FILENO)<0)_exit(126);
        ::close(fds[1]);::close(fds[0]);
        for(auto& [key,v]:extra)if(::setenv(key.c_str(),v.c_str(),1))_exit(126);
        ::execvp(argv[0],argv.data());_exit(127);
    }
    ::close(fds[1]);syscheck(pid>0,"fork");
    Text output;
    char buffer[16384];
    constexpr size_t limit=64u<<20;
    bool ok=true;
    for(;;){
        auto n=::read(in.get(),buffer,sizeof buffer);
        if(n<0&&errno==EINTR)continue;
        if(!n)break;
        if(n<0){ok=false;break;}
        if(output.size()+size_t(n)<=limit)output.append(buffer,size_t(n));
        else ok=false;
    }
    int status=0;pid_t done;
    do{done=::waitpid(pid,&status,0);}while(done<0&&errno==EINTR);
    require(done==pid&&WIFEXITED(status)&&WEXITSTATUS(status)==0,"subprocess failed: "+args[0]);
    require(ok,"could not capture child output");
    return output;
}
Words split_command(View line){
    Words words;Text token;char quote=0;bool started=false;
    auto finish=[&]{if(started)words.push_back(token);token.clear();started=false;};
    for(size_t i=0;i<line.size();++i){
        char ch=line[i];
        if(!quote&&(ch==' '||ch=='\t')){finish();continue;}
        started=true;
        if(ch==quote){quote=0;continue;}
        if(!quote&&(ch=='\''||ch=='"')){quote=ch;continue;}
        if(ch=='\\'&&quote!='\''){
            require(++i<line.size(),"trailing escape");
            if(quote=='"'&&View("\\\"$\x60").find(line[i])==View::npos)token+='\\';
            token+=line[i];continue;
        }
        require(quote||View(";&|<>()$\x60").find(ch)==View::npos,"expected a plain compile command");
        token+=ch;
    }
    require(!quote,"unclosed quote");finish();return words;
}
void prefix(){
    auto dir=directory("glm-prefix");
    auto patch=read_file(dir/"prefix.patch");
    auto begin=patch.find("\n+static unsigned StrixPrefix(");
    require(begin!=Text::npos,"missing selector");
    auto end=patch.find("\n+}\n",begin+1);
    require(end!=Text::npos,"incomplete selector");
    std::istringstream input(patch.substr(begin+1,end+3-(begin+1)));
    Text body,line;
    while(std::getline(input,line)){
        require(line.starts_with("+"),"non-contiguous selector");
        body+=line.substr(1)+"\n";
    }
    TempDir tmp(fs::temp_directory_path());
    write_new(tmp.path/"prefix.inc",body);
    auto binary=(tmp.path/"check").string();
    auto compiler=env("CXX","c++");
    execute(tmp.path,{compiler,"-std=c++20","-O2","-UNDEBUG","-I",tmp.path.string(),(dir/"check.cpp").string(),"-o",binary});
    for(Text value:{"0","1","2","3","4","5","","01","-1","6","4x"}){
        auto mode=value.size()==1&&value[0]>='0'&&value[0]<='5'?value:"0";
        execute(tmp.path,{binary,mode},{{"STRIX_GLM_PREFIX",value}});
    }
    std::cout<<"420000 seeded cases across six policies. Five invalid modes used the default.\n";
}
void hip(bool q6,View id,Words options){
    Args a(std::move(options),{"--source","--build","--patched-copy"},{"--sweep","--run"});
    require(a.positional.empty(),"unexpected HIP argument");
    auto engine=q6?"laguna":"gufo-rx4";
    auto tree=absolute_path(a.get("--source",(root()/"work"/engine).string()));
    auto build=absolute_path(a.get("--build",(root()/"build"/engine).string()));
    auto src=fs::canonical(tree/(q6?"src/models/deepseek_v4_flash/kernels/rocm/mmq/mmvq.hip.cpp":
                                    "src/families/qwen/qwen4exp_mmq/mmvq.hip.cpp"));
    auto code=read_file(absolute_path(a.get("--patched-copy",src.string())));
    auto expected=q6?"874c490a1201201b8cf09cc043072697be851205bf73b48833c2704a024a24cf":
                     "72ce7714e9d87d62460c0bba5a8e8fe9cd8f233da57c994ab88efed927f74cc7";
    require(sha256(code)==expected,"apply rows.patch to the prepared source first");
    auto marker=q6?"// Dedicated MoE multi-token kernel.":"// Integer matrix products reuse";
    auto cut=code.find(marker);
    require(cut!=Text::npos&&cut==code.rfind(marker),"unexpected HIP source layout");
    TempDir tmp(build);
    auto test=tmp.path/"check.hip.cpp",exe=tmp.path/"check";
    auto rocm=absolute_path(env("ROCM_PATH","/opt/rocm"));
    bool sweep=a.has("--sweep");
    write_new(test,code.substr(0,cut)+(sweep&&q6?"#define TEST_SWEEP\n":"")+read_file(directory(id)/"check.cpp"));
    auto commands=execute(build,{"ninja","-t","commands","gufo"});
    auto cmd=compile_args(commands,src,test,exe,rocm,sweep&&!q6);
    execute(build,cmd);
    std::cout<<"Compiled "<<id<<(sweep?" sweep":" selector")<<'\n';
    if(a.has("--run")){
        auto result=execute(build,{exe.string()});
        std::cout<<result;
        auto expected_total=q6?(sweep?"CHECK 192 2764800 0":"CHECK 96 1382400 0"):
                               (sweep?"CHECK 207 1293408 0":"CHECK 99 643248 0");
        size_t rows=0;Text line,last;
        std::istringstream output(result);
        while(std::getline(output,line)){if(line.starts_with("MEDIAN_US "))++rows;last=line;}
        require(rows==size_t(q6?32:18)&&last==expected_total,"unexpected HIP result totals");
    }
}
}
Words compile_args(const Text& commands,const fs::path& source,const fs::path& test,
                   const fs::path& binary,const fs::path& rocm,bool sweep){
    std::istringstream input(commands);Text line;Words original;
    while(std::getline(input,line)){
        if(line.find(source.string())==Text::npos||line.find("&&")!=Text::npos)continue;
        auto words=split_command(line);
        auto n=std::count(words.begin(),words.end(),source.string());
        if(!n)continue;
        require(n==1&&original.empty()&&fs::path(words.front()).filename()=="clang++","ambiguous HIP command");
        original=std::move(words);
    }
    require(!original.empty(),"no HIP compile command in Ninja build");
    // Clang deduplicates -I against its own late HIP include directory.
    // -isystem keeps a non-default SDK ahead of any distro HIP headers.
    Words args={original.front(),"-I"+source.parent_path().string(),"-isystem",(rocm/"include").string()};
    for(size_t i=1;i<original.size();++i){
        auto& arg=original[i];
        if(one_of(arg,{"-MT","-MF","-o"})){require(++i<original.size(),"missing flag value");continue;}
        if(one_of(arg,{"-c","-MD","-MMD"}))continue;
        args.push_back(arg==source.string()?test.string():arg);
    }
    require(std::count(args.begin(),args.end(),test.string())==1,"source missing");
    if(sweep)args.push_back("-DTEST_SWEEP");
    args.insert(args.end(),{"-UNDEBUG","-L"+(rocm/"lib").string(),"-lamdhip64","-o",binary.string()});
    return args;
}
void kernel_check(View id,Words options){
    if(id=="glm-prefix"){
        require(options.empty(),"prefix check takes no options");
        prefix();return;
    }
    require(one_of(id,{"glm-q6","q8-rows"}),"no HIP check for this experiment");
    hip(id=="glm-q6",id,std::move(options));
}
}
