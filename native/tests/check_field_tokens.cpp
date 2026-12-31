// SPDX-License-Identifier: MIT
#ifdef NDEBUG
#undef NDEBUG
#endif
#include "../../experiments/field-transfer/field_tokens.hpp"
#include "../../experiments/field-transfer/verify_weave.hpp"
#include <cassert>
#include <random>
#include <iostream>
using namespace strix_weave;
namespace {
struct Pieces {
    int flaw=0;
    unsigned *calls=nullptr;
    size VocabSize()const{return 256;}
    text Decode(span ids)const{
        if(calls)++*calls;
        text out;
        for(auto id:ids){assert(id>=0&&id<256);out+=static_cast<char>(id);}
        if(flaw==4&&ids.size()==24)out+="???";
        if(flaw==5&&ids.size()==39)out.back()='?';
        return out;
    }
    block Tokenize(view v)const{
        block r;
        for(unsigned char c:v)r.push_back(c);
        if(flaw==1&&!r.empty())r.front()=1;
        if(flaw==2&&r.size()>24)r[24]=256;
        if(flaw==3)r.clear();
        return r;
    }
};
}
int main(){
    verify_weave();
    const Pieces model;
    unsigned ok=0,bad=0;
    for(unsigned n=0;n<64;++n){
        text source,history,left;
        for(unsigned j=0;j<20;++j) {
            auto a=std::to_string(j*53+n*79+1250);
            auto b=std::to_string(9833451u-j*811-n*91u);
            source+=a+"/"+b+"\n";
            auto row="send(x"+b+", item_"+a+", x"+b+");\n";
            (j<6?history:left)+=row;
        }
        auto ids=model.Tokenize(source+history);
        const auto anchor=ids.back();ids.pop_back();
        const auto pos=source.size();
        for(size budget=1;budget<=65;++budget){
            auto v=forecast(model,ids,anchor,pos,budget);
            if(budget>=6&&budget<=64){
                assert(v.size()==budget&&model.Decode(v)==left.substr(0,budget));
                ++ok;
            }else{
                assert(v.empty());++bad;
            }
        }
        for(int f=1;f<=5;++f){
            assert(forecast(Pieces{f},ids,anchor,pos,15).empty());++bad;
        }
        for(size b:{size(0),size(1),pos+history.size(),size(-1),ids.size()}){
            assert(forecast(model,ids,anchor,b,15).empty());++bad;
        }
        for(int id:{-1,256,99999}){
            assert(forecast(model,ids,id,pos,15).empty());++bad;
            for(size at:{size(0),pos,ids.size()-1}){
                const auto save=ids[at];
                ids[at]=id;
                assert(forecast(model,ids,anchor,pos,15).empty());++bad;
                ids[at]=save;
            }
        }
        unsigned calls=0;
        const auto plain=model.Tokenize(text(4200,'x')+text(100,'p'));
        assert(forecast(Pieces{0,&calls},plain,33,4200,15).empty()&&calls==1);
    }
    std::mt19937 rng(87214);
    for(unsigned j=0;j<12000;++j){
        block ids(100+rng()%740);
        for(auto& q:ids)q=static_cast<int>(rng()%76)+47;
        auto cap=6+rng()%59;
        auto v=forecast(model,ids,static_cast<int>(rng()%24)+47,rng()%(ids.size()+1),cap);
        assert(v.size()<=cap);
        (void)model.Decode(v);
    }
    std::cout<<ok<<" checked, "<<bad<<" rejected, 64 fast paths, 12000 irregular inputs\n";
}
