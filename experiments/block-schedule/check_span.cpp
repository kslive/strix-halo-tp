// SPDX-License-Identifier: MIT
#include "schedule_span.hpp"
#include "strix_split.hpp"
#include <string>
#include <iostream>
#include <thread>
#include <stdexcept>
#include <array>
namespace {
void require(bool v) {if(!v)throw std::runtime_error("invalid FFN schedule");}
std::string agreement(bool pair,bool draft,bool resident,unsigned mode){
    std::string s="model=fixture max_context=2048 prefill_batch=2048";
    if(draft)s+=" dspark_exchange=2";
    if(strix_span::eligible(pair,draft,resident,mode))s+=strix_span::suffix();
    return s;
}
}
int main(){
    using namespace strix_span;
    unsigned schedules=0, agreements=0,forced=0;
    for(unsigned a=0;a<128;++a)for(unsigned b=0;b<128;++b) {
        auto id=[](unsigned x){return agreement(x&1,x&2,x&4,x>>3);};
        auto left=id(a), right=id(b);
        const bool ok_a=(a&7)==7 && (a>>3)==2;
        const bool ok_b=(b&7)==7 && (b>>3)==2;
        require(agreed(left)==ok_a && agreed(right)==ok_b);
        if(ok_a!=ok_b)require(left!=right);
        if(left==right)require(agreed(left)==agreed(right));
        ++agreements;
    }
    auto live=agreement(true,true,true,2);
    require(!agreed("") && !agreed(suffix()) && !agreed(live+"0"));
    for(bool ready:{false,true})for(unsigned n=0;n<40;++n)
    for(unsigned cells=0;cells<40;++cells)for(unsigned prev=0;prev<16;++prev){
        const strix_split::Schedule prior{prev,cells};
        const bool expected=ready && n>=2 && n<=max_rows && n==cells && prev==0;
        require(expected==extend(ready,n,cells,prev));
        if(expected){require(!prior.applies(n));++forced;}
        ++schedules;
    }
    std::array<std::thread,16> threads;
    for(unsigned i=0;i<threads.size();++i)threads[i]=std::thread([&,i]{
        auto other=agreement(true,true,true,1);
        require(!permission);
        for(unsigned j=0;j<8000;++j){
            bool choose=(i+j)%2==0;
            DecodeScope outer(choose?live:other);
            require(permission==choose);
            try{
                DecodeScope inner(choose?other:live);
                require(permission!=choose);
                if(j%17==0) throw 0;
            }catch(int){}
            require(permission==choose);
        }
        require(!permission);
    });
    for(auto& thread:threads)thread.join();
    require(!permission && forced==max_rows-1);
    std::cout<<"width "<<max_rows<<" agreements "<<agreements<<" decisions "<<schedules<<" nested "<<threads.size()*8000<<"\n";
}
