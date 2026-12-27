// Flash Next Q2. Only auxiliary tensors are converted. Expert bytes are copied verbatim.
#include "gguf.hpp"
#include <dlfcn.h>
#include <sys/file.h>
namespace st {
namespace {
constexpr View output_sha="bb3e425e0c674c9ff1d53fbcafb2ca4c59598a3e5679bee635c8f7b7fbc6261e";
using Pair=std::pair<u32,u32>;
using Errors=std::array<double,3>;
struct Converter{
    using Layout=int (*)(int,u64*,u64*);
    using Convert=int (*)(int,int,std::int64_t,const uint8_t*,u64,uint8_t*,u64,double*);
    struct Close{void operator()(void* p)const{::dlclose(p);}};
    std::unique_ptr<void,Close> handle;
    Layout layout;
    Convert run;
    explicit Converter(const fs::path& build){
        auto file=build/"fastconvert.so";
        require(fs::is_regular_file(fs::symlink_status(file)),"build fastconvert.so first");
        handle.reset(::dlopen(file.c_str(),RTLD_LOCAL|RTLD_NOW));
        if(!handle)fail("cannot load fastconvert.so or its ggml dependency");
        layout=reinterpret_cast<Layout>(::dlsym(handle.get(),"fast_layout"));
        run=reinterpret_cast<Convert>(::dlsym(handle.get(),"fast_checked"));
        require(layout&&run,"rebuild the converter using tools/build-converter.sh");
    }
    u64 size(u32 type,u64 count)const{
        u64 block=0,bytes=0;
        require(type<=42&&!layout(static_cast<int>(type),&block,&bytes)&&block&&bytes&&count&&count%block==0,"invalid ggml layout");
        return mul(count/block,bytes);
    }
};
bool ends(View key,std::initializer_list<View> suffixes){
    return std::any_of(suffixes.begin(),suffixes.end(),[&](View suffix){return key.ends_with(suffix);});
}
struct Op{Text name;u32 from,to;u64 elements,source,output;};
using Stats=std::map<Pair,std::array<u64,2>>;
void space(const fs::path& where,u64 floor){require(fs::space(where).available>floor,"insufficient free disk space");}
void flush(const Fd& dst,const Fd& src){
#ifdef __linux__
    syscheck(!::fdatasync(dst.get()),"flush tensor file");
    for(int fd:{src.get(),dst.get()})::posix_fadvise(fd,0,0,POSIX_FADV_DONTNEED);
#else
    (void)src;dst.sync();
#endif
}
}
u32 q2_target(View key,u32 t){
    if(key.ends_with("_exps.weight")){require(t==42,"expected Q2_0 routed experts");return t;}
    if(key=="per_layer_token_embd.weight"){require(t==20,"unexpected PLE type");return t;}
    if(ends(key,{"ffn_gate_inp.weight","ffn_gate_inp_shexp.weight","ssm_alpha.weight","ssm_beta.weight"}))return 0;
    if(ends(key,{"attn_k.weight","attn_q.weight","attn_v.weight","attn_output.weight","attn_qkv.weight","attn_gate.weight",
      "ssm_out.weight","ffn_gate_shexp.weight","ffn_up_shexp.weight","ffn_down_shexp.weight","ple_key.weight"})||
      one_of(key,{"token_embd.weight","output.weight"}))return 8;
    require(t==0||t==1||t==30,"unrecognized auxiliary tensor "+Text(key));return t;
}
namespace {
struct Plan{
    Header header;
    std::vector<Op> operations;
    u64 size=0;
    Plan(const Fd& f,const Converter& c,Stats& stats):header(f){
        for(auto& k:keys(header.fields))require(k.find("hadamard")==Text::npos,"unexpected Hadamard parameter");
        auto& rows=header.tensors;
        std::sort(rows.begin(),rows.end(),[](auto& a,auto& b){return a.offset<b.offset;});
        u64 offset=0,last=0,input_size=f.size()-header.bytes.size();
        for(auto& t:rows){
            auto from=t.type,to=q2_target(t.name,from);auto n=std::accumulate(t.dims.begin(),t.dims.end(),u64{1},mul);
            c.size(from,t.dims.front());c.size(to,t.dims.front());
            require(t.offset>=last,"overlapping tensors");last=add(t.offset,c.size(from,n));require(last<=input_size,"truncated tensor");
            auto output=c.size(to,n);auto& s=stats[{from,to}];s[0]++;s[1]=add(s[1],output);
            put<u32>(header.bytes,t.position,to);put<u64>(header.bytes,t.position+4,offset);
            operations.push_back({t.name,from,to,n,t.offset,offset});offset=add(offset,aligned(output));
        }
        size=add(header.bytes.size(),offset);
    }
    void verify(const Fd& file,View sha)const{
        require(file.size()==size&&Header(file).bytes==header.bytes&&file_hash(file.get())==sha,"derived header, length or checksum mismatch");
    }
};
Json repack(const Converter& c,const Plan& plan,const Fd& src,const Fd& dst,const fs::path& dir,View digest){
    require(std::count_if(plan.operations.begin(),plan.operations.end(),[](auto& op){return op.from==42&&op.to==42;})==144,"expected 144 routed banks");
    auto start=plan.header.bytes.size();
    Digest experts;
    std::map<Pair,Errors> errors;
    Text input,output;
    u64 written=0,last_sync=0;
    auto write=[&](View data){dst.write(data);written=add(written,data.size());};
    write(plan.header.bytes);
    auto last=Clock::now();
    for(auto& p:plan.operations){
        require(written==start+p.output,"unexpected tensor position");
        src.seek(start+p.source);
        auto left=p.elements;
        while(left){
            auto n=std::min<u64>(left,4u<<20);
            input.resize(c.size(p.from,n));src.read(input.data(),input.size());
            if(p.from==p.to){
                if(p.name.ends_with("_exps.weight"))experts.feed(input);
                write(input);
            }else{
                output.resize(c.size(p.to,n));auto& e=errors[{p.from,p.to}];
                int rc=c.run(p.from,p.to,n,reinterpret_cast<const uint8_t*>(input.data()),input.size(),
                    reinterpret_cast<uint8_t*>(output.data()),output.size(),e.data());
                require(rc==0,"conversion of "+p.name+" failed, code "+std::to_string(rc));write(output);
            }
            left-=n;
            if(written-last_sync>=(256u<<20)){
                flush(dst,src);space(dir,256u<<20);last_sync=written;
                if(elapsed(last)>=12){std::cout<<"wrote "<<(written>>20)<<" MiB"<<std::endl;last=Clock::now();}
            }
        }
        write(Text(aligned(written)-written,0));
    }
    dst.sync();Json stats=Json::object();
    for(auto& [key,v]:errors){
        auto round8=[](double x){return std::round(x*1e8)/1e8;};
        auto label="("+std::to_string(key.first)+", "+std::to_string(key.second)+")";
        stats[label]=Json::array({v[0]?round8(std::sqrt(v[1]/v[0])):0.,round8(v[2])});
    }
    return {{"source_digest",Text(digest)},{"sha256",Text(output_sha)},{"expert_digest",experts.finish()},{"errors",stats}};
}
}
void convert_q2(View action,const fs::path& data,const fs::path& build){
    require(one_of(action,{"inspect","build","check"}),"expected inspect, build or check");
    auto dir=derived_dir(data,"derived/fast");
    Fd lock(::open((dir/"transfer.lock").c_str(),O_NOFOLLOW|O_WRONLY|O_CREAT|O_CLOEXEC,0600));
    syscheck(!::flock(lock.get(),LOCK_EX|LOCK_NB),"another conversion is running");
    Converter c(build);
    Weights inputs(fast,data);
    std::vector<Item> files;
    for(auto& f:inputs.sources)if(f.directory==data/"large/fast")files.push_back(f);
    require(files.size()==2&&files[0].size==37623740192&&files[1].size==28800138432,"unexpected source shards");
    if(action=="build")space(dir,70000000000);
    Stats stats;
    for(size_t i=0;i<files.size();++i){
        auto& f=files[i];auto src=pinned(f.path(),f.size,f.digest);
        auto out=dir/f.path().filename();
        auto expected=i==0?output_sha:View(f.digest);
        Plan plan(src,c,stats);
        std::cout<<"shard "<<i<<" "<<plan.operations.size()<<" "<<plan.header.bytes.size()<<" "<<f.size<<" "<<plan.size<<std::endl;
        if(action=="inspect")continue;
        if(action=="check"){
            Fd ready(::open(out.c_str(),O_RDONLY|O_NOFOLLOW|O_CLOEXEC));plan.verify(ready,expected);
            std::cout<<"verified "<<i<<" "<<expected<<std::endl;continue;
        }
        auto partial=out;partial.replace_extension(".partial");
        for(auto& p:{out,partial})require(!fs::exists(fs::symlink_status(p)),"existing destination or partial file");
        TempDir tmp(dir);
        auto part=tmp.path/"ready",info=dir/"proof.json";
        Fd dst(::open(part.c_str(),O_RDWR|O_CREAT|O_EXCL|O_CLOEXEC,0600));
        if(i==0){
            require(!fs::exists(fs::symlink_status(info)),"proof already exists");
            auto report=repack(c,plan,src,dst,dir,f.digest);
            write_new(tmp.path/"proof",report.dump(2)+"\n");
        }else{
            require(plan.operations.size()==1&&plan.operations[0].name=="per_layer_token_embd.weight"&&plan.header.bytes==Header(src).bytes,"expected a byte-identical PLE shard");
            copy_exact(src,0,src.size(),dst);dst.sync();
        }
        plan.verify(dst,expected);move_new(part,out);
        if(!i)move_new(tmp.path/"proof",info);
        std::cout<<"built "<<i<<" "<<expected<<std::endl;
    }
    for(auto& [k,v]:stats)std::cout<<k.first<<" -> "<<k.second<<"  "<<v[0]<<" tensors  "<<fixed(v[1]/1e6,1)<<" MB\n";
}
}
