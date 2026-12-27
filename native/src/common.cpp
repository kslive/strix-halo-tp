#include "common.hpp"
#include <openssl/evp.h>
#include <cstdio>

namespace st {
Args::Args(Words words,std::initializer_list<View> named,std::initializer_list<View> switches){
    for(size_t i=0;i<words.size();++i){
        Text k=words[i];
        if(!k.starts_with("--")){positional.push_back(std::move(k));continue;}
        Text value;
        if(one_of(k,switches)) value="1";
        else{
            require(one_of(k,named),"unknown option "+k);
            require(++i<words.size()&&!words[i].empty()&&!words[i].starts_with("--"),"missing value for "+k);
            value=words[i];
        }
        require(flags.emplace(k,value).second,"repeated option "+k);
    }
}
fs::path root(){
    static const auto base=fs::canonical(env("STRIX_ROOT",STRIX_ROOT));return base;
}
fs::path absolute_path(const fs::path& raw){
    Text s=raw.string();
    if(s=="~"||s.starts_with("~/")){auto home=env("HOME");require(!home.empty(),"missing HOME");s=home+s.substr(1);}
    require(!s.empty()&&s.find('\0')==s.npos,"bad path");
    return fs::weakly_canonical(fs::absolute(s));
}
bool identifier(View name){
    auto letter=[](unsigned char c){return (c>='a'&&c<='z')||(c>='A'&&c<='Z')||(c>='0'&&c<='9')||c=='_';};
    return !name.empty()&&letter(name[0])&&std::all_of(name.begin(),name.end(),[&](char c){return letter(c)||c=='.'||c=='-';});
}
Text quote(View s){
    if(!s.empty()&&s.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_@%+=:,./-")==s.npos)return Text(s);
    Text out="'";for(char c:s){if(c=='\'')out+="'\"'\"'";else out+=c;}return out+"'";
}
Text join(const Words& parts,View sep){
    Text out;bool first=true;
    for(const auto& part:parts){if(!first)out+=sep;out+=part;first=false;}return out;
}
void Fd::write(View data)const{
    while(!data.empty()){
        auto n=::write(fd,data.data(),std::min<size_t>(data.size(),4u<<20));
        if(n<0&&errno==EINTR)continue;
        syscheck(n>0,"write");data.remove_prefix(static_cast<size_t>(n));
    }
}
void Fd::read(void* buf,size_t len)const{
    auto* p=static_cast<char*>(buf);
    while(len){
        auto n=::read(fd,p,std::min<size_t>(len,4u<<20));
        if(n<0&&errno==EINTR)continue;
        syscheck(n>=0,"read");require(n>0,"unexpected EOF");p+=n;len-=static_cast<size_t>(n);
    }
}
u64 Fd::size()const{
    struct stat s{};syscheck(!::fstat(fd,&s),"stat");
    require(S_ISREG(s.st_mode)&&s.st_size>=0,"expected regular file");return s.st_size;
}
u64 Fd::seek(u64 offset)const{
    require(offset<=INT64_MAX,"offset overflow");
    auto result=::lseek(fd,static_cast<off_t>(offset),SEEK_SET);syscheck(result>=0,"seek");return result;
}
TempDir::TempDir(const fs::path& parent,View prefix){
    require(prefix.find('/')==View::npos,"bad prefix");
    Text s=(parent/(Text(prefix)+"XXXXXX")).string();syscheck(::mkdtemp(s.data())!=nullptr,"create temporary directory");path=s;
}
Text read_file(const fs::path& file,size_t max){
    Fd f(::open(file.c_str(),O_RDONLY|O_CLOEXEC));
    auto size=f.size();require(size<=max,"input too large");
    Text data(size,'\0');f.read(data.data(),size);return data;
}
Json parse_json(View text){
    std::vector<std::set<Text>> keys;
    auto unique=[&](int depth,Json::parse_event_t event,Json& v){
        require(depth<=128,"JSON too deeply nested");
        using E=Json::parse_event_t;
        if(event==E::object_start)keys.emplace_back();
        else if(event==E::object_end)keys.pop_back();
        else if(event==E::key)require(!keys.empty()&&keys.back().insert(str(v)).second,"duplicate JSON key");
        return true;
    };
    try{return Json::parse(text,unique);}catch(const Json::exception&){fail("invalid JSON");}
}
Json json(const fs::path& file){return parse_json(read_file(file));}
struct Digest::State{
    EVP_MD_CTX* ctx=EVP_MD_CTX_new();
    ~State(){EVP_MD_CTX_free(ctx);}
};
Digest::Digest(bool blob):state(std::make_unique<State>()){
    require(state->ctx&&EVP_DigestInit_ex(state->ctx,blob?EVP_sha1():EVP_sha256(),nullptr)==1,"digest initialization");
}
Digest::~Digest()=default;
void Digest::feed(View s){
    require(state&&EVP_DigestUpdate(state->ctx,s.data(),s.size())==1,"digest update");
}
Text Digest::finish(){
    unsigned n=0;unsigned char result[EVP_MAX_MD_SIZE]{};
    require(state&&EVP_DigestFinal_ex(state->ctx,result,&n)==1,"digest result");state.reset();
    constexpr char digits[]="0123456789abcdef";Text h;h.reserve(2*n);
    for(unsigned i=0;i<n;++i){h+=digits[result[i]>>4];h+=digits[result[i]&15];}return h;
}
Text sha256(View s){Digest h;h.feed(s);return h.finish();}
Text file_hash(int fd,u64 offset,std::optional<u64> git_size){
    Digest h(git_size.has_value());
    if(git_size)h.feed("blob "+std::to_string(*git_size)+char{0});
    std::vector<char> buf(4u<<20);
    while(true){
        require(offset<=INT64_MAX,"hash range");
        auto n=::pread(fd,buf.data(),buf.size(),static_cast<off_t>(offset));
        if(n<0&&errno==EINTR)continue;
        syscheck(n>=0,"digest read");
        if(!n)break;
        h.feed(View(buf.data(),static_cast<size_t>(n)));offset+=n;
    }
    return h.finish();
}
Text file_hash(const fs::path& file){Fd f(::open(file.c_str(),O_RDONLY|O_CLOEXEC));return file_hash(f.get());}
Text escape_xml(View s){
    Text out;
    for(auto c:s){
        switch(c){
            case '&':out+="&amp;";break;case '<':out+="&lt;";break;case '>':out+="&gt;";break;
            case '"':out+="&quot;";break;case '\'':out+="&apos;";break;default:out+=c;
        }
    }
    return out;
}
double median(std::vector<double> data){
    require(!data.empty()&&std::all_of(data.begin(),data.end(),[](double x){return std::isfinite(x);}),"invalid median input");
    std::sort(data.begin(),data.end());return std::midpoint(data[(data.size()-1)/2],data[data.size()/2]);
}
double harmonic(const std::vector<double>& data){
    double sum=0;for(double v:data){require(v>0&&std::isfinite(v),"invalid rate");sum+=1./v;}
    require(sum>0,"empty rate set");return data.size()/sum;
}
void copy_exact(const Fd& src,u64 start,u64 length,const Fd& out){
    src.seek(start);Text buf(4u<<20,'\0');
    while(length){auto n=std::min<u64>(length,buf.size());src.read(buf.data(),n);out.write(View(buf.data(),n));length-=n;}
}
void write_new(const fs::path& file,View data){
    Fd out(::open(file.c_str(),O_CREAT|O_EXCL|O_WRONLY|O_NOFOLLOW|O_CLOEXEC,0600));
    out.write(data);out.sync();
}
void move_new(const fs::path& src,const fs::path& dest){
    require(src!=dest,"same path");
#if defined(__APPLE__)
    syscheck(!::renamex_np(src.c_str(),dest.c_str(),RENAME_EXCL),"publish new path");
#elif defined(__linux__)
    syscheck(!::renameat2(AT_FDCWD,src.c_str(),AT_FDCWD,dest.c_str(),RENAME_NOREPLACE),"publish new path");
#else
#error "Exclusive rename requires Linux or macOS"
#endif
}
}
