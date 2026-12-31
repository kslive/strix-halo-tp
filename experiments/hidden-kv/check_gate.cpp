// SPDX-License-Identifier: MIT
// Check the masked-value gate independently of the WMMA implementation.
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <limits>
#include <vector>
#include <algorithm>
#include <array>
#define CHECK(t) do { if (!(t)) {std::fprintf(stderr,"bad line %d\n",__LINE__);std::abort();} } while(false)
using u=uint32_t;
using vec=std::vector<float>;
static bool gate(const vec &m,u mc,u kv,u start,u br,u n,u rows,u g,u fold,u plane){
    const u group=g>1?start/fold:0;
    CHECK(br==16||br==32);
    const u m_offset=(fold>1?0:group)*kv+plane*rows*kv;
    const u origin=m_offset-(fold>1?0:group)*kv;
    bool hidden=false;
    if(mc<kv&&n&&n<=rows){
        const u last=n-1;
        hidden=m.at(origin+last*kv+mc)<-65504.0f;
        for(u q=last;q&&hidden;--q){
            hidden=m.at(origin+(q-1)*kv+mc)<-65504.0f;
        }
    }
    return hidden;
}
static constexpr auto inf=std::numeric_limits<float>::infinity();
int main(){
    size_t count=0,zeros=0,patterns=0,cases=0;
    constexpr u kv=83;
    for(u n:{1u,2u,3u,4u,7u,15u,16u,17u,31u,32u,33u,45u,46u,58u,64u,65u,82u})
    for(u rows:{n,((n+31u)/32u)*32u})
    for(unsigned scenario=0;scenario<5;++scenario){
        vec m(rows*kv*3u,0);
        const float masks[]={-inf,0,-0.0f,1.0f,-65504.f,-inf,-inf,inf,std::numeric_limits<float>::quiet_NaN()};
        for(u k=0;k<3;++k)for(u q=0;q<n;++q)for(u c=0;c<kv;++c){
            float v=0;
            if(scenario==0) v=c<=q?0:-inf;
            if(scenario==1) v=c<=q+1?0:-inf;
            if(scenario==2) v=masks[(c+q*13+3*k)%9];
            if(scenario==3) v=q==(k+c)%n?-65504.f:-inf;
            if(scenario==4) v=c+(k*4)<q/2||c>q?-inf:0;
            m[(k*rows+q)*kv+c]=v;
        }
        for(u br:{16u,32u})for(u g:{1u,4u,8u,16u,32u})for(u fold:{1u,br/g}){
            if(g==1&&fold!=1)continue;
            if(!fold)continue;
            ++cases;
            const u group=g>1?fold:br;
            for(u start=0;start<n;start+=group)for(u plane=0;plane<3;++plane){
                for(u c=0;c<kv+2;++c){
                    bool answer=gate(m,c,kv,start,br,n,rows,g,fold,plane);
                    bool expect=c<kv&&start<n;
                    if(expect)for(u q=0;q<n;++q){
                        if(m[(plane*rows+q)*kv+c]!=-inf)expect=false;
                    }
                    CHECK(answer==expect);
                    if(start<n&&c<kv&&scenario==0)CHECK(answer==(c>=n));
                    ++count;zeros+=answer;
                }
                ++patterns;
            }
        }
    }
    CHECK(zeros&&zeros<count&&cases>1000);
    std::printf("%zu shapes %zu tiles %zu reads %zu masked positions verified\n",cases,patterns,count,zeros);
}
