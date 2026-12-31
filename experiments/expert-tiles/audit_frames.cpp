// SPDX-License-Identifier: MIT
// Read-only audit for the seven public input probes and their warm-up.
// Start each RPC log at process startup and pass one complete log per rank.
#include <algorithm>
#include <array>
#include <charconv>
#include <cstdint>
#include <fstream>
#include <iostream>
#include <sstream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <system_error>
#include <vector>

namespace {
using u64=std::uint64_t;
using Text=std::string;
constexpr u64 stride=2*6144;
constexpr u64 reductions=211;
constexpr std::array<u64,8> requests{19,7375,46,46,196,42,41,50};
constexpr std::string_view label="STRIX_FRAMES";
void check(bool value) {
    if(!value)throw std::runtime_error("Incomplete or inconsistent GLM-5.4 exchange record");
}
u64 number(std::string_view input) {
    u64 v=0;
    const auto *end=input.data()+input.size();
    const auto result=std::from_chars(input.data(),end,v);
    check(result.ptr==end && result.ec==std::errc{} && (input.size()==1 || input.front()!='0'));
    return v;
}
struct Record {
    u64 operations=0,bytes=0,frames=0;
};
template<class Push>
Record sequence(u64 batch,Push push) {
    check(batch==128 || batch==256 || batch==512 || batch==1024 || batch==2048);
    Record result;
    for(const auto prompt:requests){
        for(u64 left=prompt;left;){
            const auto part=std::min(batch,left);
            left-=part;
            const auto size=part*stride;
            if(size<=131072)continue;
            for(u64 r=0;r<reductions;++r){
                ++result.operations;
                result.bytes+=size;
                result.frames+=(size+131071)/131072;
                push(result.operations,result.bytes,size);
            }
        }
    }
    return result;
}
struct Reader {
    std::istream& source;
    u64 lines=0;
    bool next(Text& line) {
        while(std::getline(source,line)){
            check(++lines<=2000000 && line.size()<=65536);
            if(line.find(label)==Text::npos)continue;
            check(!source.eof() && line.size()<128 && line.compare(0,label.size(),label)==0);
            return true;
        }
        check(source.eof() && !source.bad());
        return false;
    }
};
Text format(unsigned rank,u64 index,u64 bytes,u64 size){
    return Text(label)+" "+std::to_string(rank)+" 1 "+std::to_string(index)+" "+
        std::to_string(bytes)+" "+std::to_string(size);
}
// An audit event is emitted only after the reference transfer and memcmp.
// Validate the two observed transcripts against the expected request lengths.
Record audit(u64 batch,std::istream& first,std::istream& second){
    std::array<Reader,2> readers{{{first},{second}}};
    Text line;
    const auto result=sequence(batch,[&](u64 n,u64 bytes,u64 size){
        for(unsigned rank=0;rank<2;++rank)
            check(readers[rank].next(line) && line==format(rank,n,bytes,size));
    });
    for(auto& reader:readers)check(!reader.next(line));
    return result;
}
void test(){
    unsigned rejected=0;
    for(u64 batch:{128,256,512,1024,2048}){
        std::array<Text,2> logs;
        const auto info=sequence(batch,[&](u64 n,u64 b,u64 s){
            for(unsigned rank=0;rank<2;++rank)logs[rank]+=format(rank,n,b,s)+"\n";
        });
        auto run=[&](const Text& left,const Text& right){
            std::istringstream a(left),b(right);
            const auto observed=audit(batch,a,b);
            check(observed.bytes==info.bytes && observed.operations==info.operations && observed.frames==info.frames);
        };
        run("initialization\n"+logs[0],logs[1]+"shutdown\n");
        auto reject=[&](const Text& left,const Text& right){
            try{ run(left,right); }
            catch(const std::runtime_error&){ ++rejected;return; }
            throw std::logic_error("Invalid evidence accepted");
        };
        reject(logs[1],logs[0]);
        reject(logs[0],logs[1]+logs[1]);
        reject(logs[0].substr(0,logs[0].size()-1),logs[1]);
        reject(logs[0],"");
        reject(logs[0]+"STRIX_FRAMES mismatch\n",logs[1]);
        reject(logs[0],logs[1].substr(logs[1].find('\n')+1));
        reject("x"+logs[0],logs[1]);
        for(std::size_t p=label.size()+1;p<logs[0].find('\n');++p){
            auto altered=logs[0];altered[p]='x';
            reject(altered,logs[1]);
        }
    }
    std::cout<<"checked 5 microbatch sizes and rejected "<<rejected<<" corrupt transcripts\n";
}
}
int main(int argc,char **argv){
    try{
        if(argc==2 && Text(argv[1])=="--self-test"){test();return 0;}
        if(argc!=4)throw std::runtime_error("Usage: audit-frames BATCH RANK0_LOG RANK1_LOG");
        std::ifstream a(argv[2]),b(argv[3]);
        check(a.is_open() && b.is_open());
        const auto result=audit(number(argv[1]),a,b);
        std::cout<<result.operations<<" reductions, "<<result.bytes<<" bytes and "<<result.frames
                 <<" frames per direction\n";
        return 0;
    }catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
}
