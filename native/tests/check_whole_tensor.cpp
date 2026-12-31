// SPDX-License-Identifier: MIT
#ifdef NDEBUG
#undef NDEBUG
#endif
#include "../../experiments/paired-upload/whole_tensor.hpp"
#include <cassert>
#include <cstdio>
#include <string>
#include <fcntl.h>
using strix_stage::Reader;
namespace {
size_t copied=0,passed=0,negative=0;
template<class F> void reject(F f){
    try{f();}catch(const std::exception&){++negative;return;}
    std::abort();
}
template<bool check> void test(int fd,const std::vector<unsigned char>& file){
    struct Span{size_t start,bytes,alignment;};
    std::vector<Span> spans={{0,1,1},{0,1,4096},{11,31,16},{1,4096,4096},
                            {65530,(16u<<20)+15,65536},{0,file.size(),4096},
                            {file.size()-2,2,65536}};
    for(unsigned i=0;i<256;++i){
        auto start=size_t(i*123217ull)%(file.size()-129239);
        spans.push_back({start,i*497u+13,1u<<(i%17)});
    }
    Reader<check> r;
    assert(!r.complete());
    assert(!r.add(-1,&r,0,1,1) && !r.add(fd,&r,0,1,0) && !r.add(fd,&r,0,1,3));
    assert(!r.add(fd,nullptr,0,1,1) && !r.add(fd,&r,0,1,131072));
    assert(!r.add(fd,&r,SIZE_MAX-14,4,4096) && !r.add(fd,&r,0,0,4096));
    assert(!r.add(fd,&r,13,1536ull<<20,65536) && !r.add(fd,&r,0,SIZE_MAX,1));
    for(auto& d:spans)assert(r.add(fd,&d,d.start,d.bytes,d.alignment));
    auto no=[](const void*,size_t,size_t){std::abort();};
    reject([&]{r.upload(&spans[0],1,no);});
    r.start();
    assert(!r.add(fd,&r,0,1,4096) && r.reserved()>file.size());
    reject([&]{r.start();});
    reject([&]{r.upload(&spans[1],1,no);});
    reject([&]{r.upload(&spans[0],2,no);});
    size_t i=0,bytes=0;
    for(const auto& d:spans){
        r.upload(&d,d.bytes,[&](const unsigned char *p,size_t off,size_t n){
            assert(!off && n==d.bytes && std::memcmp(p,file.data()+d.start,n)==0);
            ++i;
            bytes+=n;
        });
        assert(r.count()==i && r.bytes()==bytes && r.checked()==(check?bytes:0));
    }
    reject([&]{r.upload(&spans[0],1,no);});
    assert(r.complete() && i==spans.size());
    copied+=bytes;
    passed+=i;
}
}
int main(){
    std::vector<unsigned char> image((17u<<20)+213);
    for(size_t i=0;i<image.size();++i)image[i]=(i*229u ^ (i>>12) ^ (i>>17))&255u;
    char path[]="/tmp/whole-data-XXXXXX";
    int src=::mkstemp(path);
    assert(src>=0 && ::write(src,image.data(),image.size())==ssize_t(image.size()) && ::fsync(src)==0);
    int fd=src;
#if defined(STRIX_TEST_DIRECT) && defined(__linux__)
    fd=::open(path,O_RDONLY|O_DIRECT|O_CLOEXEC);
    assert(fd>=0);
#endif
    assert(::unlink(path)==0);
    test<true>(fd,image);test<false>(fd,image);
    for(int i=0;i<72;++i){
        Reader<> r;
        for(unsigned j=0;j<20;++j)assert(r.add(fd,&r,23,4096,4096));
        r.start();
        for(int j=0;j<i%7;++j)r.upload(&r,4096,[](const void*,size_t,size_t){});
        if(i%2)reject([&]{r.upload(&r,4096,[](const void*,size_t,size_t){throw std::runtime_error("cancelled");});});
    }
    {
        Reader<> empty;
        empty.start();
        assert(empty.complete() && empty.count()==0);
        Reader<> short_file;
        assert(short_file.add(fd,&empty,image.size()-1,2,4096));
        short_file.start();
        reject([&]{short_file.upload(&empty,2,[](const void*,size_t,size_t){std::abort();});});
    }
    if(fd!=src)assert(::close(fd)==0);
    assert(::close(src)==0);
    {
        Reader<true> bad;
        assert(bad.add(src,&bad,0,512,512));
        bad.start();
        reject([&]{bad.upload(&bad,512,[](const void*,size_t,size_t){std::abort();});});
    }
    std::printf("whole %zu tensors, %zu bytes, %zu exceptions, 72 cancellations\n",passed,copied,negative);
}
