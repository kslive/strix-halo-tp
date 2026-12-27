// Standalone loopback build. No station inventory or service installers required.
#include "router.hpp"
using namespace station;
int main(int argc,char** argv){return command([&]{
    ::signal(SIGPIPE,SIG_IGN);
    Args args({argv+1,argv+argc},{"--config","--port"},{"--help","--check","--probe"});
    if(args.has("--help")){
        std::cout<<"station-router --config FILE [--port PORT | --check | --probe]\n";return;
    }
    require(args.positional.empty()&&args.has("--check")+args.has("--probe")+args.has("--port")<=1,"unexpected arguments");
    auto cfg=config(args.need("--config"));
    auto path=path_of(cfg.at("lock_path"));
    require(path.has_filename()&&path.filename()!="."&&path.filename()!="..","expected a lock file");
    private_dir(path.parent_path());
    auto port=parse_port(args.get("--port","18080"));
    auto r=std::make_shared<Router>(cfg);
    for(auto& model:r->models)require(model.addr.port()!=port||args.has("--check")||args.has("--probe"),"router and engine must use different ports");
    if(args.has("--check")||args.has("--probe")){
        bool ready=true;
        for(auto& b:r->models){
            bool ok=b.available()&&(!args.has("--probe")||b.active(now()+3s).has_value());
            std::cout<<b.id<<(ok?" ok\n":" unavailable\n");ready&=ok;
        }
        require(ready,"one or more profiles unavailable");return;
    }
    auto server=listen_tcp(address("127.0.0.1",port));
    r->status();
    Listener api(std::move(server),r->capacity(),[r](int fd){r->route(fd);});
    log("Router ready on loopback port "+std::to_string(port));
    for(;;)::pause();
});}
