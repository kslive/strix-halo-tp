// SPDX-License-Identifier: MIT
#include "splice.hpp"
#include <cassert>
#include <cstdio>
#include <random>
#include <limits>
#include <numeric>
using namespace strix_splice;

// An independent artificial oracle. No names, languages or task structures.
static void append(tokens & out,const tokens & s){out.insert(out.end(),s.begin(),s.end());}
static tokens generate(const tokens & a,const tokens & b){
    tokens out;
    for(token i=1;i<=29;++i){
        for(token j=0;j<7;++j)out.push_back(i*16+j);
        append(out,a);
        for(token j=7;j<13;++j)out.push_back(i*16+j);
        append(out,b);
    }
    return out;
}
static tokens test(const tokens & src,const tokens & out,size_t n,size_t width){
    tokens history(src);
    const auto lim=history.size();
    assert(n>=1&&n<out.size());
    history.insert(history.end(),out.begin(),out.begin()+n-1);
    return propose(history,out[n-1],lim,width);
}
static size_t match(const tokens & hint,const tokens & out,size_t p){
    size_t i=0;
    while(i<hint.size()&&p+i<out.size()&&hint[i]==out[p+i])++i;
    return i;
}
static void verify_budget(){
    horizon x;
    assert(x.allowance(1010,1200)==63);
    for(std::size_t i=0;i<1000;++i){
        horizon h;
        const std::size_t at=1090+i;
        h.verified(at,63,63);
        assert(h.allowance(at+64,cap)==1023);
        assert(h.allowance(at+73,cap)==63);
        assert(h.allowance(at+64,108)==108);
        h.verified(at+64,1023,1023);
        assert(h.allowance(at+1088,cap)==1023);
        for(std::size_t ok=0;ok<=1023;++ok){
            auto next=h;
            next.verified(at+1088,1023,ok);
            assert(next.allowance(at+1089+ok,1200)==(ok==1023?1023:63));
        }
        h.verified(at+1088,1023,1024);
        assert(h.limit==63&&h.last==0);
    }
}
int main(){
    verify_budget();
    for(std::size_t index0=0;index0<1023;++index0){
        for(token stop:{-3,0,9,10,16}){
            tokens row(1023,4);
            row[index0]=stop;
            trim_controls(row,10,[](token t){assert(t>=0&&t<10);return t==9||t==0;});
            assert(row.size()==(index0<8?0:index0));
            assert(std::all_of(row.begin(),row.end(),[](token t){return t==4;}));
        }
    }
    assert(!can_propose(-0.2f)&&!can_propose(INFINITY)&&!can_propose(NAN));
    assert(can_propose(0)&&can_propose(0.7f)&&can_propose(1.f)&&can_propose(1.45f));
    for(std::size_t period=6;period<=24;++period){
        tokens data(1600,17);
        for(std::size_t i=0;i<1000;i+=period)data[i]=91;
        for(std::size_t i=1150;i<data.size();i+=period)data[i]=91;
        const token a=91,b=311;
        fit f;
        f.end=731;
        f.edits.push_back({phrase(&a,1),phrase(&b,1),4});
        auto last=f.region_limit(data.data(),data.size(),1023);
        assert(last>=1000&&last<1030);
        const auto guess=f.emit(data.data(),data.size(),1023);
        assert(guess.size()==last-f.end);
        for(std::size_t j=0;j<guess.size();++j)
            assert(guess[j]==(data[f.end+j]==a?b:17));
    }
    using namespace strix_splice;
    std::mt19937 rng(919231);
    size_t accepted=0,proposed=0,skips=0,attempt=0,count=0;
    const tokens from{6100},side{6200,6201};
    auto base=generate(from,side);
    for(const tokens & repl:std::vector<tokens>{{6100},{7100},{7200,7201},{7300,7301,7302},{}}){
        auto aa=generate(repl,side);
        const size_t width=64;
        for(size_t p=1;p<aa.size();++p){
            auto next=test(base,aa,p,width);
            assert(next.size()<=width);
            if(next.empty()){++skips;continue;}
            assert(p>=24 && next.size()>=8);
            size_t k=match(next,aa,p);
            proposed+=next.size();accepted+=k;++attempt;
            assert(k==next.size());
        }
        ++count;
    }
    assert(attempt>900&&accepted>70000);
    auto aa=generate({7100},{7200});
    assert(test(base,aa,120,128).empty());
    auto change=test(base,aa,125,128);
    assert(change.size()==128 && match(change,aa,125)==128);
    auto mixed=base;append(mixed,base);
    auto v1=test(mixed,aa,125,128);
    assert(v1==change);
    mixed[145]=9400;
    auto v2=test(mixed,aa,125,128);
    assert(v2.empty());
    tokens x;
    assert(propose(x,5,0,33).empty() && propose(base,2,base.size()+1,16).empty());
    assert(propose(base,-1,240,16).empty());
    for(size_t k:{0u,1u,7u,1024u,2030u})assert(test(base,aa,120,k).empty());
    const tokens many(1024,1);
    assert(propose(many,1,700,64).empty());
    for(size_t i=0;i<20000;++i){
        size_t n=rng()%760,bound=rng()%(n+17),cap0=rng()%1197;
        int range=1+int(rng()%44);
        tokens in(n);
        for(auto & t:in)t=int(rng()%range);
        if(n && rng()%3==0)in[rng()%n]=-1;
        token last=token(rng()%range);
        auto r=propose(in,last,bound,cap0);
        assert(r.size()<=std::min(cap0,cap));
        if(!r.empty()){
            assert(bound<=n && r.size()>=8);
            for(auto t:r)assert(t>=0&&t<range);
        }
        // The verifier accepts exactly the common prefix, then inserts
        // its own next token even when no candidate matched.
        tokens gold(180,token(9182));
        if(!r.empty())std::copy_n(r.begin(),rng()%(r.size()+1),gold.begin());
        size_t k=match(r,gold,0);
        tokens consumed(r.begin(),r.begin()+k);
        consumed.push_back(gold[k]);
        assert(std::equal(consumed.begin(),consumed.end(),gold.begin()));
    }
    std::printf("%zu shapes, %zu offers, %zu skips, %zu/%zu agree, 20000 fuzz\n",
                count,attempt,skips,accepted,proposed);
}
