// Compare two loopback routers sharing the same resident model. Record timings only.
#include "bench.hpp"
#include "routes.hpp"
#include <csignal>
using namespace st;
namespace {
struct Routes{
    std::array<Port,2> ports;
    Text model;
    std::array<Json,2> stamps{};
    void check(int changed=-1,bool init=false){
        for(int i=0;i<2;++i){
            auto [active,t]=idle_snapshot(ports[i]);
            require(active==model,"resident model changed");
            if(!init)require((i==changed)!=same_json(t,stamps[i]),"missing or extra request");
            stamps[i]=std::move(t);
        }
    }
    std::pair<Json,Text> capture(int route,const Json& spec){
        check();
        std::vector<std::pair<Text,double>> packets;
        size_t bytes=0;
        auto seconds=transfer(spec,ports[route],model,[&](View data,double time){
            bytes=add(bytes,data.size());
            require(packets.size()<65536&&bytes<=(16u<<20),"stream too large");
            packets.emplace_back(data,time);
        });
        check(route);
        Stream stream;
        for(auto& [chars,time]:packets)stream.feed(chars,time);
        stream.complete(seconds);
        auto row=stream.summarize(spec,seconds);
        const auto n=count(row.at("tokens"));
        require(!stream.thought&&stream.calls.empty()&&!stream.content.empty(),"non-text stream");
        require(spec.at("task")=="warm"||(n==320&&stream.last>*stream.first&&stream.finish=="length"),"invalid speed stream");
        Text hash=getstr(row,"sha256");row.erase("sha256");
        row["route"]=route?"candidate":"control";row["chunks"]=packets.size();row["bytes"]=bytes;
        if(stream.timings.contains("predicted_per_second")&&stream.timings.at("predicted_per_second").is_number())
            row["engine_rate"]=real(stream.timings.at("predicted_per_second"));
        return {std::move(row),std::move(hash)};
    }
};
}
int main(int argc,char** argv){return command([&]{
    ::signal(SIGPIPE,SIG_IGN);
    Args args({argv+1,argv+argc},{"--control","--candidate","--model","--family","--out","--blocks","--report"},{"--help","--published"});
    if(args.has("--help")){
        std::cout<<"routes --control PORT --candidate PORT --model ID --family TYPE --out NEW.json [--blocks 1]\n"
                   "routes --published | --report FILE.json\n";return;
    }
    require(args.positional.empty(),"unexpected argument");
    if(args.has("--report")||args.has("--published")){
        require(args.flags.size()==1,"choose one report");
        auto stats=args.has("--published")?routes::published():routes::analyze(json(args.need("--report")));
        stats.print(std::cout);return;
    }
    Routes r{{parse_port(args.need("--control")),parse_port(args.need("--candidate"))},args.need("--model")};
    require(r.ports[0]!=r.ports[1],"expected separate endpoints");validate_model(r.model);
    auto family=args.need("--family");auto blocks=integer(args.get("--blocks","1"),16);require(blocks,"invalid block count");
    Suite suite;suite.tasks(family,"speed",0);
    auto tasks=keys(suite.prompts.at("fixed"));require(tasks.size()==10,"expected ten tasks");
    Fd out(::open(args.need("--out").c_str(),O_WRONLY|O_CREAT|O_EXCL|O_CLOEXEC,0600));
    r.check(-1,true);
    auto warm=suite.spec(r.model,family,"warm",0);
    auto baseline=r.capture(0,warm),candidate=r.capture(1,warm);
    require(baseline.second==candidate.second,"warmup mismatch");
    Json rows=Json::array();bool ok=true;
    for(size_t block=0;block<blocks;++block){
        for(size_t pass=0;pass<2;++pass){
            for(size_t j=0;j<tasks.size();++j){
                auto i=pass?tasks.size()-1-j:j;
                auto spec=suite.spec(r.model,family,tasks[i],0);
                // One request body, one client, two routes. Reverse which route sees each prompt first.
                int start=(i+pass+block)%2;
                auto a=r.capture(start,spec);
                auto b=r.capture(1-start,spec);
                bool match=a.second==b.second&&a.first.at("prompt")==b.first.at("prompt");
                ok=ok&&match;
                for(Json* row:{&a.first,&b.first}){
                    (*row)["matched"]=match;(*row)["block"]=block+1;(*row)["pass"]=pass+1;
                    rows.push_back(std::move(*row));
                }
                std::cout<<rows.size()<<"/"<<40*blocks<<"  "<<tasks[i]<<"  "<<(match?"matched":"mismatch")<<std::endl;
            }
        }
    }
    Json data={{"rows",std::move(rows)}};
    out.write(data.dump(2)+"\n");out.sync();require(ok,"mismatched replies");
    routes::analyze(data).print(std::cout);
});}
