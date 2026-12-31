// SPDX-License-Identifier: MIT
#pragma once
#include "weave.hpp"
#include <cassert>
#include <random>
#include <string>
#include <cstdio>
static void verify_weave(){
    using std::string;
    using std::to_string;
    const auto infer=[](const string& a,const string& b){
        return strix_weave::propose(a,b);
    };
    std::mt19937 rng(43858);
    size_t success=0,matched=0;
    for(unsigned seed=0;seed<256;++seed){
        string src,ans,remaining;
        for(unsigned j=0;j<20;++j){
            auto a=to_string(j*53+seed*79);
            auto b=to_string(9833451u-j*811-seed*91u);
            src+=a+"/"+b+"\n";
            auto row="send(x"+b+", item_"+a+", x"+b+");\n";
            (j<6?ans:remaining)+=row;
        }
        auto got=infer(src,ans);
        assert(got.size()>=100&&remaining.substr(0,got.size())==got);
        for(unsigned k=1;k<12;++k){
            auto s=infer(src,ans+remaining.substr(0,k));
            assert(s.empty()||remaining.substr(k,s.size())==s);
            if(!s.empty()){++success;matched+=s.size();}
        }
    }
    assert(success>=1600&&matched>530000);
    for(unsigned seed=0;seed<256;++seed){
        string input,prefix;
        for(unsigned j=0;j<20;++j){
            auto a=to_string(103000+j*73+seed*79);
            auto b=to_string(9833451u-j*811-seed*91u);
            input+=a+"/"+b+"\n";
            if(j<11&&j!=5)prefix+="send(x"+b+", item_"+a+", x"+b+");\n";
        }
        // Five good suffix rows mask a skipped record earlier on.
        assert(infer(input,prefix).empty());
        auto other=input+input;
        assert(infer(other,prefix).empty());
    }
    string src="33 no\n77 yes\n440 no\n128 yes\n9999 no\n12 yes\n19 yes\n10 no\n48 no\n5 yes\n4 no\n";
    string hist="emit(33, false)\nemit(77, true)\nemit(440, false)\nemit(128, true)\n";
    const string gold="emit(9999, false)\nemit(12, true)\nemit(19, true)\nemit(10, false)\nemit(48, false)\nemit(5, true)\nemit(4, false)\n";
    const auto result=infer(src,hist);
    assert(result.size()>42 && result==gold.substr(0,result.size()));
    const auto shifted=src.substr(0,src.find("9999"))+"10 unknown\n10 unknown\n10 unknown\n";
    assert(infer(shifted,hist).empty());
    assert(infer(src,"").empty()&&infer("",hist).empty()&&infer(src,hist+"???").empty());
    for(const auto& bad:{string(65537,'\n'),string(65536,' '),string(500,'a'),src+string(1,'\0')}){
        assert(infer(bad,hist).empty());
        assert(infer(src,bad).empty());
    }
    string other=src.substr(0,src.find("9999"))+"111 no\n23 yes\n77 no\n11 yes\n";
    assert(infer(src+other,hist).empty());
    for(unsigned i=0;i<5000;++i){
        auto gen=[&](size_t n){
            string v;
            auto levels=1u+rng()%127;
            for(size_t j=0;j<n;++j)v+=static_cast<char>(1u+rng()%levels);
            return v;
        };
        auto a=gen(rng()%540),b=gen(rng()%340);
        if(i%3==0)b=hist.substr(0,rng()%hist.size())+b;
        auto y=infer(a,b);
        assert(y.size()<=strix_weave::max_out);
        for(char c:y)assert(a.find(c)!=string::npos||b.find(c)!=string::npos);
    }
    std::printf("verified weave %zu continuations %zu bytes, 5000 stress cases\n",success,matched);
}
