// SPDX-License-Identifier: MIT
#include "duplex_window.hpp"
#include <array>
#include <cstdio>
#include <cstdlib>
#include <vector>

#define CHECK(test) do { if (!(test)) { std::fprintf(stderr,"check failed %d\n",__LINE__);std::exit(2); } }while(0)
namespace {
using namespace strix_frames;
int exercise(std::size_t n,int fail_at,bool contents) {
    std::array<int,2> held{-1,-1};
    std::size_t written=0,done=0,consumed=0;
    int steps=0;
    std::vector<unsigned char> in,out;
    if (contents) {
        in.resize(n);out.resize(n);
        for(std::size_t i=0;i<n;++i)in[i]=static_cast<unsigned char>(i*19+37*(i/frame)+11);
    }
    const auto next=[&](){ CHECK(!fail_at||steps<fail_at);return ++steps!=fail_at; };
    const bool ok=exchange(n,[&](unsigned slot,std::size_t off,std::size_t size){
        CHECK(slot<2 && held[slot]<0 && slot==(off/frame)%2);
        CHECK(off==written && size>0 && size<=frame && off+size<=n && (size==frame||off+size==n));
        CHECK(written+size<=done+2*frame && written+size<=consumed+3*frame);
        if (!next()) return false;
        held[slot]=static_cast<int>(off);
        written+=size;
        return true;
    },[&](unsigned slot){
        CHECK(slot<2 && held[slot]==static_cast<int>(done));
        if(!next())return false;
        held[slot]=-1;
        done+=std::min(n-done,frame);
        return true;
    },[&](std::size_t off,std::size_t size){
        CHECK(off==consumed && size>0 && size<=frame && off+size==done && done<=written);
        if(!next())return false;
        if(contents)std::memcpy(out.data()+off,in.data()+off,size);
        consumed+=size;
        return true;
    });
    if(!eligible(n)){
        CHECK(!ok && steps==0);
    }else if(fail_at){
        CHECK(!ok && steps==fail_at);
    }else {
        CHECK(ok && held[0]==-1 && held[1]==-1 && written==n && done==n && consumed==n && in==out);
        CHECK(steps==int((n+frame-1)/frame)*3);
    }
    return steps;
}
}
int main(){
    using namespace strix_frames;
    CHECK(parse("verify")==Mode::verify && parse("on")==Mode::run && parse("1")==Mode::off);
    CHECK(parse(nullptr)==Mode::off && parse("")==Mode::off && parse("on ")==Mode::off);
    std::size_t good=0,bad=0,rejected=0;
    for(std::size_t i=0;i<=4096;++i){
        std::size_t n=i*hidden*2;
        CHECK(eligible(n)==(i>=11 && i<=2048));
        const int steps=exercise(n,0,i==11||i==32||i==65||i==512||i==2048);
        if(!steps)++rejected;else ++good;
        CHECK(!exercise(n+1,0,false));
        CHECK(!exercise(n-1,0,false));
        rejected+=2;
        if(i==11||i%32==0||i==2047)for(int j=1;j<=steps;++j){
            CHECK(exercise(n,j,false)==j);
            ++bad;
        }
    }
    CHECK(good==2038 && rejected==10253 && bad>18000);
    std::printf("frames %zu legal, %zu invalid, %zu injected\n",good,rejected,bad);
}
