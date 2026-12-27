// Read bounded GGUF v3 descriptors. No allocation proportional to tensor payload.
#include "gguf.hpp"
namespace st {
namespace {
class Reader{
    int fd;
    u64 limit;
    Text buffer;
    size_t i=0;
    View take(u64 length){
        require(length<=limit-i,"GGUF header exceeds file or bound");
        if(i+length>buffer.size()){
            auto n=std::min<u64>(limit,std::max<u64>(65536,std::max<u64>(i+length,buffer.size()*2)));
            auto at=buffer.size();buffer.resize(n);
            while(at<n){
                auto r=::pread(fd,buffer.data()+at,n-at,at);
                if(r<0&&errno==EINTR)continue;
                require(r>0,"truncated GGUF header");at+=r;
            }
        }
        auto start=i;i+=length;
        return View(buffer).substr(start,length);
    }
public:
    explicit Reader(const Fd& file):fd(file.get()),limit(std::min<u64>(file.size(),128u<<20)){}
    template<class T>T num(){return get<T>(take(sizeof(T)),0);}
    Text text(){
        auto size=num<u64>();require(size<=4096,"unexpected GGUF key size");return Text(take(size));
    }
    size_t pos()const{return i;}
    Text finish(size_t length){
        require(length>=i,"invalid position");take(length-i);buffer.resize(length);return std::move(buffer);
    }
    Json field(u32 type,bool keep,int depth=0){
        constexpr std::array<unsigned,13> sizes={1,1,2,2,4,4,4,1,0,0,8,8,8};
        require(type<sizes.size()&&depth<=3,"invalid metadata type");
        if(type==8){
            if(keep)return text();
            take(num<u64>());return nullptr;
        }
        if(type==9){
            auto code=num<u32>();auto n=num<u64>();
            require(n<=5000000&&code<sizes.size(),"array bounds");
            if(keep){
                require(n<=64,"oversized retained field");
                Json a=Json::array();while(n--)a.push_back(field(code,true,depth+1));return a;
            }
            if(sizes[code])take(mul(sizes[code],n));else while(n--)field(code,false,depth+1);
            return nullptr;
        }
        if(!keep){take(sizes[type]);return nullptr;}
        switch(type){
            case 0:return num<std::uint8_t>();case 1:return num<std::int8_t>();
            case 2:return num<std::uint16_t>();case 3:return num<std::int16_t>();
            case 4:return num<u32>();case 5:return num<std::int32_t>();
            case 6:return num<float>();
            case 7:{auto v=num<std::uint8_t>();require(v<=1,"bad boolean");return v==1;}
            case 10:return num<u64>();case 11:return num<std::int64_t>();case 12:return num<double>();
            default:fail("invalid field type");
        }
    }
};
}
Header::Header(const Fd& file){
    Reader r(file);require(r.num<u32>()==0x46554747&&r.num<u32>()==3,"expected GGUF v3");
    auto nt=r.num<u64>(),nk=r.num<u64>();require(nt<=131072&&nk<=8192,"header count bounds");
    for(u64 i=0;i<nk;++i){
        auto name=r.text();auto type=r.num<u32>();
        require(!fields.contains(name),"duplicate GGUF key");
        if(name=="general.alignment")require(type==4,"unsupported alignment type");
        bool keep=one_of(name,{"general.architecture","general.alignment","dflash.target_layers","dflash.context_length",
            "tokenizer.ggml.mask_token_id","dflash.attention.causal","dflash.target_feature_tap","dflash.logit_scale","dflash.target_feature"});
        fields[name]=r.field(type,keep);
    }
    require(fields.value("general.alignment",32)==32,"expected alignment 32");
    std::set<Text> names;
    for(u64 i=0;i<nt;++i){
        Tensor t{};t.name=r.text();auto rank=r.num<u32>();
        require(names.insert(t.name).second&&rank>0&&rank<=4,"invalid tensor name or rank");
        for(u32 j=0;j<rank;++j){auto dim=r.num<u64>();require(dim,"empty tensor dimension");t.dims.push_back(dim);}
        t.position=r.pos();t.type=r.num<u32>();t.offset=r.num<u64>();
        require(!(t.offset%32),"unaligned tensor");tensors.push_back(std::move(t));
    }
    end=r.pos();bytes=r.finish(nt?aligned(end):end);
    auto n=file.size();
    for(auto& t:tensors)require(t.offset<n-bytes.size(),"tensor extends past input");
}
}
