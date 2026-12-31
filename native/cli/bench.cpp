#include "bench.hpp"
using namespace st;
using Rows=std::span<const Json>;
void group(View name,Rows rows){
    auto n=std::count_if(rows.begin(),rows.end(),[](auto& row){return row.value("valid",false);});
    std::cout<<name<<" "<<n<<" / "<<rows.size()<<'\n';
}
int main(int argc,char** argv){return command([&]{
    Args a({argv+1,argv+argc},{"--model","--family","--port","--suite","--out","--budget","--temperature","--seed"},{"--help","--plan","--digests"});
    if(a.has("--help")){
        std::cout<<"bench --model ID --family qwen|glm|muse|minimax|deepseek [--port PORT] "
                   "[--suite api|glm54-probe|glm54-boot|glm54-repeat|speed|holdout-forward|holdout-reverse|short-forward|short-reverse|edges|long-forward|long-reverse|cross-forward|cross-reverse|smoke|quality|budget|q397|q397-screen] [--digests] [--budget N] (--out NEW.jsonl | --plan)\n"
                   "For DeepSeek short, holdout, smoke and quality trials, add --temperature server|0|1 [--seed N].\n";
        return;
    }
    require(a.positional.empty()&&a.has("--out")!=a.has("--plan"),"choose --out or --plan");
    auto family=a.need("--family"),model=a.need("--model"),suite=a.get("--suite","speed");
    auto port=parse_port(a.get("--port",family=="deepseek"?"19561":"8080"));
    const bool cross=one_of(suite,{"cross-forward","cross-reverse"});
    auto budget=integer(a.get("--budget",cross||one_of(suite,{"api","glm54-probe","glm54-boot","glm54-repeat","edges","speed","long-forward","long-reverse","holdout-forward","holdout-reverse","short-forward","short-reverse"})?"0":"128"),UINT32_MAX);
    const bool glm54=suite=="glm54-probe"||suite=="glm54-boot"||suite=="glm54-repeat";
    Suite config;auto requests=config.plan(model,family,suite,budget);
    const bool edges=suite=="edges";
    const bool sampled=a.has("--temperature");
    const bool compare=suite.starts_with("holdout-")||suite.starts_with("short-");
    std::optional<u32> seed;
    if(a.has("--seed")){
        require(sampled,"seed requires --temperature");
        seed=static_cast<u32>(integer(a.need("--seed"),UINT32_MAX));
    }
    if(sampled){
        require(family=="deepseek" && (compare || one_of(suite,{"smoke","quality"})),
                "sampling requires a DeepSeek short, holdout, smoke or quality trial");
        sampled_plan(requests,a.need("--temperature"),seed);
    }
    std::vector<Json> rows;
    if(a.has("--plan")){
        for(auto& spec:requests)std::cout<<spec.dump()<<'\n';
        require(std::cout.good(),"failed to write plan");return;
    }
    Fd out(::open(a.need("--out").c_str(),O_WRONLY|O_CREAT|O_EXCL|O_CLOEXEC,0600));
    for(auto& spec:requests){
        auto name=str(spec.at("task"));auto r=request(spec,port,model);
        // Hash visible output and tool calls locally. Keep unrounded timestamps
        // for paired runs without retaining completion text.
        auto row=config.row(r.stream,spec,r.seconds,glm54||compare||sampled||edges||cross||suite=="api"||a.has("--digests"));
        if(glm54){
            const auto& t=r.stream.timings;
            require(t.is_object() && count(t.at("predicted_n"))==count(row.at("tokens")),"missing model counters");
            const auto n=t.contains("draft_n")?count(t.at("draft_n")):0;
            const auto k=t.contains("draft_n_accepted")?count(t.at("draft_n_accepted")):0;
            require(t.contains("draft_n")==t.contains("draft_n_accepted") && k<=n &&
                    k<=count(row.at("tokens")),"invalid draft acceptance");
            if(suite=="glm54-repeat"&&t.contains("cache_n")){
                const auto cached=count(t.at("cache_n"));
                require(row.at("cache").is_null()||count(row.at("cache"))==cached,"conflicting KV cache counts");
                row["cache"]=cached;
            }
            row["proposed"]=n;
            row["accepted"]=k;
        }
        if(edges){
            const auto& body=spec.at("body");
            for(auto field:{"seed","temperature"})row[field]=body.contains(field)?body.at(field):Json(nullptr);
            // These deliberately truncated responses test transport and sampling, not task quality.
            row.erase("valid");
            const auto n=count(row.at("tokens"));
            const auto finish=str(row.at("finish"));
            const auto hash=str(row.at("digest"));
            const bool valid=n>0&&n<=count(row.at("limit")) &&
                (finish=="stop" || (finish=="length" && n==count(row.at("limit")))) &&
                count(row.at("reason_chars"))==0 && hash.size()==64 &&
                hash.find_first_not_of("0123456789abcdef")==Text::npos;
            require(valid,"invalid edge probe");
            if(body.contains("temperature")){
                require(!rows.empty(),"missing reference");
                const auto& previous=rows.back();
                require(previous.at("digest")==row.at("digest") && previous.at("tokens")==row.at("tokens") &&
                        previous.at("finish")==row.at("finish"),"temperature mismatch");
            }
            row["valid"]=true;
        }
        if(sampled){
            row["temperature"]=a.need("--temperature")=="server"?Json(nullptr):Json(integer(a.need("--temperature"),1));
            row["seed"]=seed?Json(*seed):Json(nullptr);
        }
        if(family=="minimax")row["reasoning_budget"]=name.starts_with("think_")?Json(nullptr):Json(budget);
        out.write(row.dump()+"\n");
        std::cout<<name<<"  "<<row.at("tokens")<<" tokens  "<<row.at("rate")<<" tok/s  "
                 <<(row.contains("valid")?row.at("valid").dump():"")<<std::endl;
        if(name!="warm")rows.push_back(std::move(row));
    }
    Rows view(rows);
    if(suite=="glm54-repeat"){
        require(view.size()==15,"missing repeat rows");
        std::cout<<summary(view.first(8)).dump(2)<<'\n';
        size_t matches=0;
        for(size_t i=0;i<4;++i){
            const auto& left=view[i];
            const auto& right=view[7-i];
            require(!count(left.at("cache"))&&!count(right.at("cache")),"expected uncached requests");
            require(left.at("task")==right.at("task")&&left.at("prompt")==right.at("prompt"),
                    "different repeated prompts");
            const auto same=str(left.at("digest"))==str(right.at("digest"));
            std::cout<<str(left.at("task"))<<(same?" matched":" changed")<<'\n';
            matches+=same;
        }
        std::cout<<"Visible answer matches: "<<matches<<" / 4\n";
        group("checks",view.subspan(8));
    }else if(glm54){
        const bool probe=suite=="glm54-probe";
        require(view.size()==(probe?11U:3U),"missing GLM-5.4 rows");
        if(probe){
            const auto long_form=view.first(4);
            std::cout<<summary(long_form).dump(2)<<'\n';
            u64 a=0,d=0;
            for(const auto& r:long_form){
                a+=count(r.at("accepted"));
                d+=count(r.at("proposed"));
            }
            if(d)std::cout<<"long answers, accepted / proposed = "<<a<<" / "<<d<<'\n';
        }
        group("checks",view.subspan(probe?4:0));
    }else if(suite=="api"){
        const size_t n=family=="muse"?10:20;
        require(view.size()==n+52,"incomplete API retest");
        std::cout<<summary(view.first(n)).dump(2)<<'\n';
        group("smoke",view.subspan(n,4));
        group("standard",view.subspan(n+4,24));
        group("thinking",view.subspan(n+28,24));
    }else if(cross){
        std::cout<<variable_summary(view,1024).dump(2)<<'\n';
    }else if(sampled&&compare){
        std::cout<<variable_summary(view,suite.starts_with("holdout-")?1024:320).dump(2)<<'\n';
    }else if(suite=="q397"){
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
