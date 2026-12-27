#include "lab.hpp"
#include "gguf.hpp"
#include "replay.hpp"
using namespace st;
using namespace st::lab;
namespace {
void headers(std::ostream& sink){
    // Descriptor-only fixtures, one sentinel byte per file. No model data.
    auto data=read(mini,"inventory.json");
    std::array<Text,5> bodies;
    std::array<u64,5> counts{};
    std::map<Text,u64> blocks;
    size_t i=0;
    for(auto& row:data.at("shapes")){
        auto key=str(row[0]);
        for(u64 j=0;j<count(row.back());j++){
            auto& stream=bodies[i%5];counts[i++%5]++;
            put_text(stream,"blk."+std::to_string(blocks[key]++)+"."+key);
            append<u32>(stream,row.size()-3);
            for(size_t d=2;d+1<row.size();d++)append<u64>(stream,count(row[d]));
            append<u32>(stream,count(row[1]));append<u64>(stream,0);
        }
    }
    TempDir tmp(fs::temp_directory_path());fs::path last;
    for(size_t k=0;k<5;k++){
        Text s="GGUF";append<u32>(s,3);append(s,counts[k]);append<u64>(s,0);
        s+=bodies[k];s.resize(aligned(s.size())+1);
        last=tmp.path/("MiniMax-M3.1-Flash-UD-IQ3_S-0000"+std::to_string(k+1)+"-of-00005.gguf");
        write_new(last,s);
    }
    footprint(data,tmp.path,sink);
    fs::remove(last);rejects([&]{footprint(data,tmp.path,sink);});
    data["shapes"][0][2]=UINT64_MAX;rejects([&]{footprint(data,{},sink);});
}
void compile_line(){
    Text cmd="'/compiler path/clang++' -O3 -DNAME=\"a b\" -MD -MF aux.d -MT file.o -o file.o -x hip -c '/src path/file.cpp'";
    auto parse=[](const Text& script){
        return compile_args(script,"/src path/file.cpp","/tmp/test.cpp","/tmp/out","/rocm",true);
    };
    require(parse(cmd)==Words{"/compiler path/clang++","-I/src path","-isystem","/rocm/include","-O3","-DNAME=a b","-x","hip","/tmp/test.cpp",
                              "-DTEST_SWEEP","-UNDEBUG","-L/rocm/lib","-lamdhip64","-o","/tmp/out"},"HIP argument conversion");
    for(auto& bad:Words{cmd+"\n"+cmd,cmd+" -o",cmd+"; echo foo",cmd+" && false",cmd+" '","other -c '/src path/file.cpp'"})
        rejects([&]{parse(bad);});
}
void malformed(std::ostream& sink){
    auto d=read("stream-languages","deepseek-full.json");
    auto ref=json(model_dir(deep)/"speed-1m.json").at("speed");
    auto full=scan::full_comparison(d,ref);
    require(f(full.direct.central())=="39.87"&&f(full.scanner.central())=="39.75"&&full.wins==9,"full comparison");
    for(auto field:{"matched","first_ns","pass","chars","task","language"}){
        auto bad=d;bad["rows"][3][field]=nullptr;rejects([&]{scan::full_comparison(bad,ref);});
    }
    for(View id:{"gufo-cover","gufo-prefetch","q8-rows","glm-prefix","glm-q6"}){
        auto rows=read(id);rows[0]["speed"][4]["tokens"]=319;
        rejects([&]{validate_trials(id,rows,sink);});
    }
    for(View id:{"q8-rows","glm-q6"}){
        auto k=read(id,"kernels.json");
        if(id=="q8-rows")k["selector"]["mismatches"]=1;else k["counts"]["sweep"][2]=2;
        rejects([&]{kernels(id,k,sink);});
    }
    for(View id:{"iq3-s","q8-0"}){
        auto data=read_file(directory(id)/"timings.csv");auto page=guide(id);
        auto start=data.find('\n')+1;
        auto duplicate=data+data.substr(start,data.find('\n',start)-start+1);
        rejects([&]{csv_report(id,duplicate,page,sink);});
        rejects([&]{csv_report(id,data.substr(0,start),page,sink);});
        rejects([&]{csv_report(id,data,"",sink);});
    }
    for(View id:{"q397-dense","q397-router"}){
        auto data=read(id);data["repeat"][1]["checks"][4]["tokens"]=0;
        rejects([&]{overlays(id,data,sink);});
    }
    auto graph=read("minimax-graphs");
    graph["per-width"][2]["widths"]="bad";rejects([&]{mini_graphs(graph,sink);});
    auto tr=read("strix","transport.json");
    tr[0]["trials"][4]["gap_us"]=1;rejects([&]{transport(tr,sink);});
    auto x=read(q4,"rebuild.json"),y=read(q4,"measurements.json").at("passes").at("two");
    x["speed"][1]["prompt"]=1;rejects([&]{rebuild(x,y,sink);});
    auto z=read("dflash-graphs"),v=json(model_dir(big)/"measurements.json").at("passes").at("two").at("rows");
    auto trace=read_file(directory("dflash-graphs")/"steps.csv");
    rejects([&]{dflash(z,v,trace.substr(0,trace.size()/2),sink);});
}
}
int main(){return command([]{
    std::ostringstream sink;
    compile_line();headers(sink);malformed(sink);
    std::cout<<"Archive validation, five synthetic GGUF headers and HIP commands passed\n";
});}
