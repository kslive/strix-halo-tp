// SPDX-License-Identifier: MIT
// Restore execution-layer metadata for one specific GLM-5.4 DFlash2 GGUF.
// Never overwrite the input. Verify the source, header, tensor bytes and derived file.
#include <openssl/evp.h>
#include <algorithm>
#include <array>
#include <bit>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>
namespace {
constexpr std::uint64_t bytes=1132707904;
constexpr auto original="d3aec27c61ea442efaf8ab9801edc056153b466ce00758187a4955567f03d4c5";
constexpr auto converted="164c97ae27e5a090dc460e24dc0765b46d315f212a130a5a63dee7fb58d530ed";
constexpr std::array<std::int32_t,5> input{83,89,95,101,107}, layers{82,88,94,100,106};
using Path=std::filesystem::path;
void check(bool v,const char *msg){if(!v)throw std::runtime_error(msg);}
struct Hash{
    EVP_MD_CTX *ctx=EVP_MD_CTX_new();
    Hash(){check(ctx&&EVP_DigestInit_ex(ctx,EVP_sha256(),nullptr)==1,"digest init");}
    Hash(const Hash&)=delete;
    ~Hash(){EVP_MD_CTX_free(ctx);}
    void add(const char* p,size_t n){check(EVP_DigestUpdate(ctx,p,n)==1,"digest update");}
    std::string done(){
        std::array<unsigned char,EVP_MAX_MD_SIZE> out{};
        unsigned len=0;
        check(EVP_DigestFinal_ex(ctx,out.data(),&len)==1&&len==32,"digest finish");
        std::string result;
        constexpr const char* hex="0123456789abcdef";
        for(unsigned i=0;i<len;++i){result+=hex[out[i]>>4];result+=hex[out[i]&15];}
        return result;
    }
};
void fix(std::vector<char>& buf){
    static_assert(std::endian::native==std::endian::little);
    constexpr std::string_view key="dflash.target_layers";
    constexpr size_t offset=1298;
    const auto at=offset-sizeof(input.data()[0])*2-sizeof(std::uint64_t)-key.size();
    check(buf.size()>=65536&&!std::memcmp(buf.data(),"GGUF",4),"GGUF header required");
    check(std::memcmp(buf.data()+at,key.data(),key.size())==0,"metadata key mismatch");
    constexpr std::array<std::uint32_t,4> tag{9,5,5,0};
    check(std::memcmp(buf.data()+offset-sizeof(tag),tag.data(),sizeof(tag))==0,"expected 5 signed metadata entries");
    check(std::memcmp(buf.data()+offset,input.data(),sizeof(input))==0,"unexpected layer selection");
    std::memcpy(buf.data()+offset,layers.data(),sizeof(layers));
}
void derive(const Path& src,const Path& file){
    check(std::filesystem::is_regular_file(std::filesystem::symlink_status(src))&&
        std::filesystem::file_size(src)==bytes,"wrong input file");
    std::ifstream in(src,std::ios::binary);
    check(in.good(),"unreadable input");
    std::vector<char> buf(2*1024*1024);
    Hash before,after;
    int fd=::open(file.c_str(),O_WRONLY|O_CREAT|O_EXCL|O_CLOEXEC|O_NOFOLLOW,0600);
    check(fd>=0,"cannot create exclusive temporary output");
    try{
        for(std::uint64_t pos=0;pos<bytes;){
            const auto n=std::min<std::uint64_t>(buf.size(),bytes-pos);
            check(bool(in.read(buf.data(),std::streamsize(n))),"read input");
            before.add(buf.data(),n);
            if(!pos)fix(buf);
            after.add(buf.data(),n);
            for(size_t sent=0;sent<n;){
                const auto k=::write(fd,buf.data()+sent,n-sent);
                check(k>0,"write output");sent+=size_t(k);
            }
            pos+=n;
        }
        check(in.peek()==std::char_traits<char>::eof()&&before.done()==original&&after.done()==converted,"GGUF digest mismatch");
        check(::fsync(fd)==0,"sync output");
        const int rc=::close(fd);fd=-1;check(rc==0,"close output");
    }catch(...){if(fd>=0)::close(fd);::unlink(file.c_str());throw;}
}
void verify(const Path& src,const Path& file){
    check(std::filesystem::is_regular_file(std::filesystem::symlink_status(src))&&
        std::filesystem::is_regular_file(std::filesystem::symlink_status(file))&&
        std::filesystem::file_size(src)==bytes&&std::filesystem::file_size(file)==bytes,"file size changed");
    std::ifstream a(src,std::ios::binary), b(file,std::ios::binary);
    Hash ha,hb;std::vector<char> left(2*1024*1024),right(left.size());
    for(std::uint64_t pos=0;pos<bytes;){
        const auto n=std::min<std::uint64_t>(left.size(),bytes-pos);
        check(bool(a.read(left.data(),std::streamsize(n)))&&bool(b.read(right.data(),std::streamsize(n))),"incomplete read");
        ha.add(left.data(),n);hb.add(right.data(),n);
        if(!pos)fix(left);
        check(std::memcmp(left.data(),right.data(),n)==0,"non-metadata change");
        pos+=n;
    }
    check(ha.done()==original&&hb.done()==converted,"GGUF verification failed");
}
}
int main(int argc,char** argv){
    try{
        check(argc==3,"usage: bind-draft ORIGINAL.gguf DERIVED.gguf");
        const Path src=argv[1],dst=argv[2];
        if(!std::filesystem::exists(dst)){
            const Path temp=dst.string()+".part";
            derive(src,temp);
            try{
                verify(src,temp);
                check(::link(temp.c_str(),dst.c_str())==0,"output already exists");
                check(::unlink(temp.c_str())==0,"remove temporary link");
            }catch(...){::unlink(temp.c_str());throw;}
        }else verify(src,dst);
        std::cout<<"checked "<<bytes<<" bytes, 5 layer IDs, unchanged tensors\n";
    }catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
}
