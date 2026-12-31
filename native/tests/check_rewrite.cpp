// SPDX-License-Identifier: MIT
#include "../../experiments/repeated-edits/rewrite.hpp"
#include <chrono>
#include <cstdlib>
#include <iostream>
#include <random>
#include <stdexcept>
#include <vector>
namespace {
using namespace strix_rewrite;
using row = std::vector<token>;
void check(bool value) { if(!value)throw std::runtime_error("invalid rewrite"); }
struct script {
    row input,output;
    std::vector<std::pair<size,size>> sites;
    void copy(std::initializer_list<token> values){
        for(auto v:values){input.push_back(v);output.push_back(v);}
    }
    void change(const row& old,const row& now){
        input.insert(input.end(),old.begin(),old.end());
        output.insert(output.end(),now.begin(),now.end());
    }
    script(const row& old,const row& now,unsigned seed,bool mixed=false,bool two=false){
        std::mt19937 gen(seed);
        for(unsigned j=0;j<20;++j){
            copy({7,8,token(8000+(gen()%17000)),17,18,19});
            sites.emplace_back(input.size(),output.size());
            change(old,mixed&&(j&1)?row{9001,9002}:now);
            copy({22,23,24,token(1000+j),45,46,47});
            if(two)change({79,72},{93});
            copy({55,56,57,token(2000+j),token(50+gen()%100),511});
        }
    }
    row ids(size q)const{
        auto s=input;
        s.insert(s.end(),output.begin(),output.begin()+q-1);
        return s;
    }
    candidate call(size j,size width,size ahead=0)const{
        const auto [p,q]=sites.at(j);
        return propose(ids(q-ahead),output[q-ahead-1],input.size(),p-ahead,width);
    }
};
}
int main(int argc,char**){
    size good=0,bad=0,hit=0,alternate=0;
    for(unsigned seed:{0u,219u,4509u,324791u}){
        for(unsigned a=0;a<=max_gap;++a)for(unsigned b=0;b<=max_gap;++b){
            if(!a&&!b)continue;
            row old(a),now(b);
            for(unsigned k=0;k<a;++k)old[k]=token(580+k);
            for(unsigned k=0;k<b;++k)now[k]=token(710+k);
            script x(old,now,seed,false,true);
            for(size j:{4u,9u,12u,16u})for(size limit:{8u,12u,15u,16u,20u,32u,64u}){
                const auto p=x.call(j,limit);
                const auto start=x.sites[j].second;
                check(p.n>=6&&p.n<=limit&&p.first==0);
                check(std::equal(p.ids.begin(),p.ids.begin()+p.n,x.output.begin()+start));
                good+=p.n;
                ++hit;
                // Two confirmed changes are necessary, a single one is insufficient.
                check(!x.call(1,limit).n);
                ++bad;
            }
            script y(old,now,seed,true,false);
            check(!y.call(9,15).n);++bad;
            for(size j=4;j<=17;++j)for(size d=0;d<=2;++d){
                auto p=x.call(j,15,d);
                check(p.n&&p.first==d);
                check(std::equal(p.ids.begin(),p.ids.begin()+p.n,x.output.begin()+x.sites.at(j).second-d));
                ++alternate;
            }
        }
    }
    script x({661},{811,812},990);
    const auto [p,q]=x.sites[8];const auto b=x.input.size();
    auto ids=x.ids(q);
    auto last=x.output[q-1];
    check(!propose(ids,-1,b,p,15).n);
    check(!propose(ids,last+1,b,p,15).n);
    check(!propose(ids,last,b,b,15).n);
    for(size z:{size(0),size(1),size(5),max_block+1,size(-1)}){
        check(!propose(ids,last,b,p,z).n);
        if(z<24||z>ids.size()){
            check(!propose(ids,last,b,z,15).n);
            check(!propose(ids,last,z,p,15).n);
        }
    }
    std::mt19937 gen(781017u);
    size trials=0,issued=0;
    for(unsigned test=0;test<30000;++test){
        row z(gen()%768);
        const auto letters=gen()%17+1;
        for(auto& t:z)t=token(gen()%letters);
        size boundary=gen()%(z.size()+1),site=gen()%(boundary+1);
        const auto a=token(gen()%letters);
        size width=gen()%68;
        const auto m=propose(z,a,boundary,site,width);
        check(m.n<=width&&m.n<=max_block);
        if(m.n){check(m.n>=6&&m.changes&&m.first<m.n);++issued;}
        ++trials;
    }
    check(issued==0);
    std::cout<<"checked "<<hit<<" blocks, "<<good<<" exact proposal tokens, "<<alternate
             <<" shifted cursors, "<<bad<<" abstentions, "<<trials<<" random windows, "<<issued<<" proposals\n";
    if(argc>1){
        size total=0;
        auto t=std::chrono::steady_clock::now();
        for(size i=0;i<200000;++i){
            ids[0]=token(i);
            total+=propose(ids,last,b,p,15).n;
        }
        check(total==3000000);
        std::cout<<"ns per lookup "<<std::chrono::duration<double,std::nano>(std::chrono::steady_clock::now()-t).count()/200000<<"\n";
    }
}
