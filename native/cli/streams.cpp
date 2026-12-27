// An optional isolated C++ subprocess versus direct stream delivery on the same host.
#include "replay.hpp"
#include <csignal>
using namespace st;
using namespace st::scan;
namespace {
struct Capture{Json row;Text hash;Packets packets;};
struct Client{
    Suite suite;
    fs::path worker;
    Port port;
    Text model,family;
    bool guard;
    std::optional<Json> snapshot;
    void check(bool after){
        if(!guard)return;
        auto [active,stamp]=idle_snapshot(port);
        if(after){require(active==model,"router changed model");snapshot=stamp;}
        else if(snapshot)require(active==model&&same_json(*snapshot,stamp),"another request finished");
    }
    Capture capture(View task,Worker* reader){
        check(false);
        if(reader)require(!reader->send({}),"scanner reset");
        auto spec=suite.spec(model,family,task,0);
        std::vector<double> times;std::vector<unsigned char> flags;
        Packets packets;u64 bytes=0;
        auto seconds=transfer(spec,port,model,[&](View data,double at){
            auto start=Clock::now();
            if(reader)flags.push_back(reader->send(data));
            double received=at+elapsed(start);
            bytes=add(bytes,data.size());
            require(packets.size()<65536&&bytes<=16777216&&!data.empty()&&data.size()<=65536,"stream bound exceeded");
            times.push_back(received);packets.emplace_back(data);
        });
        check(true);
        // Score after receipt so JSON parsing cannot hold up the next transfer.
        Stream stream;Reference ref;
        for(size_t i=0;i<packets.size();++i){
            auto expected=ref.feed(packets[i]);
            require(!reader||expected==flags[i],"live framing mismatch");stream.feed(packets[i],times[i]);
        }
        stream.complete(seconds);
        auto stats=stream.summarize(spec,seconds);auto n=count(stream.usage.at("completion_tokens"));
        require(ref.done&&!stream.thought&&stream.calls.empty()&&!stream.content.empty(),"non-text stream");
        auto ns=[&](View key){return std::llround(real(stats.at(key))*1e9);};
        auto first=ns("first"),last=ns("last");
        require(task=="warm"||(n==320&&last>first&&stream.finish=="length"),"invalid speed stream");
        Json row={{"task",task},{"tokens",n},{"chunks",packets.size()},{"bytes",bytes},{"first_ns",first},{"last_ns",last}};
        for(auto key:{"prompt","chars","finish","reason_chars"})row[key]=stats.at(key);
        return {std::move(row),str(stats.at("sha256")),std::move(packets)};
    }
    Json complete_suite(){
        // Each reader sees the benchmark's exact forward then reverse order.
        // For each prompt the second pass also reverses which reader goes first.
        auto tasks=keys(suite.prompts.at("fixed"));
        require(tasks.size()==10&&family!="muse","full comparison needs the two-pass speed suite");
        capture("warm",nullptr);
        Worker scanner(worker);
        Json rows=Json::array();
        for(size_t pass=0;pass<2;++pass){
            for(size_t j=0;j<tasks.size();++j){
                size_t index=pass?tasks.size()-1-j:j;
                auto& task=tasks[index];
                std::array<Capture,2> pair;
                for(size_t k=0;k<2;++k){
                    size_t reader=(k+index+pass)%2;
                    auto result=capture(task,reader?&scanner:nullptr);
                    result.row["language"]=reader?"cpp":"direct";
                    result.row["pass"]=pass+1;
                    pair[k]=std::move(result);
                }
                bool match=pair[0].hash==pair[1].hash;
                for(auto& c:pair){
                    c.row["matched"]=match;
                    rows.push_back(std::move(c.row));
                }
                std::cout<<rows.size()<<"/40  "<<task<<"  "<<(match?"matched":"mismatch")<<std::endl;
            }
        }
        scanner.close();
        return {{"rows",std::move(rows)},{"replay",Json::array()}};
    }
    Json live(unsigned blocks){
        capture("warm",nullptr);Worker scanner(worker);
        Words tasks={"py_cache","en_sky","ts_queue","ru_rail"};
        Json rows=Json::array(),replays=Json::array();
        for(unsigned block=0;block<blocks;++block){
            std::map<Text,Capture> direct;
            std::vector<std::pair<Json,Text>> candidates;
            for(unsigned r=0;r<2;++r){
                for(unsigned j=0;j<4;++j){
                    auto i=block%2?3-j:j;auto& task=tasks[i];
                    bool subprocess=(r+i+block)%2!=0;
                    auto result=capture(task,subprocess?&scanner:nullptr);
                    auto& row=result.row;
                    row["language"]=subprocess?"cpp":"direct";row["round"]=r+1;row["block"]=block+1;
                    candidates.emplace_back(row,result.hash);
                    if(!subprocess)direct.emplace(task,std::move(result));
                }
            }
            for(auto& [row,hash]:candidates){
                row["matched"]=direct.at(str(row.at("task"))).hash==hash;
                rows.push_back(std::move(row));
            }
            for(auto& task:tasks){
                check(false);auto item=replay(worker,direct.at(task).packets,7,32);
                item["task"]=task;item["block"]=block+1;replays.push_back(std::move(item));
            }
        }
        scanner.close();return {{"rows",std::move(rows)},{"replay",std::move(replays)}};
    }
};
}
int main(int argc,char** argv){return command([&]{
    ::signal(SIGPIPE,SIG_IGN);
    Args a({argv+1,argv+argc},{"--model","--port","--family","--out","--blocks"},{"--verify","--history","--help","--guard-router","--full"});
    require(a.positional.empty(),"unknown argument");
    if(a.has("--help")){
        std::cout<<"streams [--history | --verify | --model ID --family TYPE --port PORT --out NEW.json [--full | --blocks 1] [--guard-router]]\n";return;
    }
    if(a.has("--history")){require(a.flags.size()==1,"unexpected option");history();return;}
    auto worker=fs::canonical(fs::path(argv[0])).parent_path()/"scan-cpp";
    require(fs::is_regular_file(worker),"missing adjacent scan-cpp binary");
    auto checks=verify(worker);
    if(!a.has("--model")){
        require(a.flags.empty()||(a.flags.size()==1&&a.has("--verify")),"missing model or unexpected option");
        Json report={{"checks",checks}};
        if(!a.has("--verify"))report["synthetic"]=replay(worker,fixture(320),15,256);
        std::cout<<report.dump(2)<<'\n';return;
    }
    require(!a.has("--verify"),"unexpected verification flag");
    require(!a.has("--full")||!a.has("--blocks"),"--full sets both passes");
    auto blocks=integer(a.get("--blocks","1"),16);require(blocks,"expected 1 to 16 blocks");
    Client c{Suite{},worker,parse_port(a.need("--port")),a.need("--model"),a.need("--family"),a.has("--guard-router"),{}};
    c.suite.tasks(c.family,"speed",0);validate_model(c.model);
    Fd out(::open(a.need("--out").c_str(),O_WRONLY|O_CREAT|O_EXCL|O_CLOEXEC,0600));
    auto d=a.has("--full")?c.complete_suite():c.live(blocks);d["checks"]=checks;
    out.write(d.dump(2)+"\n");out.sync();
    for(auto& row:d.at("rows"))require(row.at("matched").get<bool>(),"response differs from control");
    std::cout<<d.at("rows").size()<<" matched replies, "<<d.at("replay").size()<<" replays\n";
});}
