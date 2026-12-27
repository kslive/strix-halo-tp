#include "strix_width.hpp"
#include <array>
#include <cstdio>
#include <cmath>
#include <limits>
#include <random>
using A=std::array<float,5>;
int main(){
    std::mt19937 rng(217);
    float gain{};
    int n=0;
    for(unsigned mode=0;mode<=6;++mode){
        for(unsigned limit=0;limit<=6;++limit){
            for(unsigned k=0;k<2000;++k){
                A a{};
                for(auto& q:a) q = k==1?1.f:k==0?0.f:float(rng()%10000)/9999.f;
                const auto n1 = strix_width::choose(mode,a.data(),limit,&gain);
                if(n1>limit || n1>5 || !(gain>=0.f) || !std::isfinite(gain))return 1;
                if((mode==0 || mode>5 || limit>5 || limit==0) && n1!=0) return 2;
                if(mode && mode<=5 && limit<=5){
                    if((k==1 || mode==3) && n1!=limit)return 3;
                    if(k==0 && mode!=3 && n1!=(mode==4?std::min(limit,2u):0u))return 4;
                    if(limit>0){
                        A b=a;
                        for(unsigned i=limit;i<5;++i)b[i]=1.f-b[i];
                        if(strix_width::choose(mode,b.data(),limit,&gain)!=n1)return 5;
                    }
                }
                ++n;
            }
        }
        A a{1,1,1,1,1};
        if(strix_width::choose(mode,nullptr,5,&gain)!=0)return 6;
        for(unsigned i=0;i<5;++i){
            a[i]=std::numeric_limits<float>::quiet_NaN();
            if(strix_width::choose(mode,a.data(),5,&gain)>i)return 7;
            a[i]=1.f;
        }
    }
    std::printf("width tests %d\n",n);
}
