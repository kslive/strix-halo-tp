#include "base.hpp"
using namespace station;
int main(){return command([]{
    TempDir tmp(fs::canonical(fs::temp_directory_path()));private_dir(tmp.path);
    auto p=tmp.path/"settings";atomic_file(p,"{}");require(config(p).is_object(),"read settings");
    atomic_file(p,"[]");require(config(p).is_array(),"replace settings");
    fs::create_symlink(p,tmp.path/"link");
    rejects([&]{config(tmp.path/"link");});
    rejects([&]{owned(p,1);});
    auto lock=lock_file(tmp.path/"lock");require(try_lock(lock.get())&&!try_lock(lock_file(tmp.path/"lock").get()),"lock exclusion");
    require(execute({"/bin/echo","hello"},2s).output=="hello\n","child");
    require(execute({"/bin/sh","-c","printf %s \"$X_VALUE\""},2s,true,64,{{"X_VALUE","42"}}).output=="42","env");
    require(execute({"/bin/sh","-c","exit 5"},2s,false).code==5,"child status");
    rejects([]{execute({"/bin/sleep","1"},5ms);});
    rejects([]{execute({"/bin/echo","body"},1s,true,2);});
    require(ident().size()==32&&ident()!=ident(),"random ids");
});}
