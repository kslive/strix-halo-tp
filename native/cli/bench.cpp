#include "bench.hpp"
using namespace st;
using Rows=std::span<const Json>;
void group(View name,Rows rows){
    auto n=std::count_if(rows.begin(),rows.end(),[](auto& row){return row.value("valid",false);});
    std::cout<<name<<" "<<n<<" / "<<rows.size()<<'\n';
}
int main(int argc,char** argv){return command([&]{
    Args a({argv+1,argv+argc},{"--model","--family","--port","--suite","--out","--budget"},{"--help","--plan"});
    if(a.has("--help")){
        std::cout<<"bench --model ID --family qwen|glm|muse|minimax|deepseek [--port PORT] "
                   "[--suite speed|holdout-forward|holdout-reverse|short-forward|short-reverse|long-forward|long-reverse|smoke|quality|budget|q397|q397-screen] [--budget N] (--out NEW.jsonl | --plan)\n";
        return;
    }
    require(a.positional.empty()&&a.has("--out")!=a.has("--plan"),"choose --out or --plan");
    auto family=a.need("--family"),model=a.need("--model"),suite=a.get("--suite","speed");
    auto port=parse_port(a.get("--port",family=="deepseek"?"19561":"8080"));
    auto budget=integer(a.get("--budget",one_of(suite,{"speed","long-forward","long-reverse","holdout-forward","holdout-reverse","short-forward","short-reverse"})?"0":"128"),UINT32_MAX);
    Suite config;auto requests=config.plan(model,family,suite,budget);
    std::vector<Json> rows;
    if(a.has("--plan")){
        for(auto& spec:requests)std::cout<<spec.dump()<<'\n';
        require(std::cout.good(),"failed to write plan");return;
    }
    Fd out(::open(a.need("--out").c_str(),O_WRONLY|O_CREAT|O_EXCL|O_CLOEXEC,0600));
    for(auto& spec:requests){
        auto name=str(spec.at("task"));auto r=request(spec,port,model);
        // The two fixed DeepSeek suites also retain the digest and unrounded
        // endpoints so a reader can compare repeated answers offline.
        const bool compare=suite.starts_with("holdout-")||suite.starts_with("short-");
        auto row=config.row(r.stream,spec,r.seconds,compare);
        if(family=="minimax")row["reasoning_budget"]=name.starts_with("think_")?Json(nullptr):Json(budget);
        out.write(row.dump()+"\n");
        std::cout<<name<<"  "<<row.at("tokens")<<" tokens  "<<row.at("rate")<<" tok/s  "
                 <<(row.contains("valid")?row.at("valid").dump():"")<<std::endl;
        if(name!="warm")rows.push_back(std::move(row));
    }
    Rows view(rows);
    if(suite=="q397"){
        require(view.size()==75,"397B length");
        std::cout<<summary(view.first(20)).dump(2)<<'\n';group("controls",view.subspan(20,7));
        group("standard",view.subspan(27,24));group("thinking",view.subspan(51));
    }else if(suite=="speed"||suite.starts_with("short-")||suite=="q397-screen")std::cout<<summary(view).dump(2)<<'\n';
    else if(suite.starts_with("holdout-"))std::cout<<summary(view,1024).dump(2)<<'\n';
    else if(suite.starts_with("long-"))std::cout<<long_summary(view).dump(2)<<'\n';
    else if(suite=="budget"){group("controls",view.first(3));group("strict",view.subspan(3));}
    else if(suite=="quality"){group("standard",view.first(24));group("thinking",view.subspan(24));}
    else group("standard",view);
});}
