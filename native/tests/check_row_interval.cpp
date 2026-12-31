// SPDX-License-Identifier: MIT
#include "../../experiments/prompt-partition/row_interval.hpp"
#include <array>
#include <cstdint>
#include <iostream>
#include <limits>
#include <stdexcept>
#include <vector>
using namespace strix_interval;
static void check(bool result){ if(!result)throw std::runtime_error("row interval"); }
int main(){
    std::uint64_t tests=0,rows=0,partial=0,duplicates=0;
    for(int count=-200;count<=65536;++count){
        auto p=plan(count);
        if(count<threshold||count>4096){check(!irregular(count)&&p.total==0&&p.count==0);continue;}
        check(irregular(count)==(count%512!=0));
        check(p.total==count && p.count>=32 && p.count<=2048 && p.start(1)+p.count==count);
        if(count%512==0)check(p.start(1)==count/2 && p.amount(0)==256);
        std::vector<std::uint32_t> input(count),output(count,0);
        std::array<std::uint32_t,512> stage{};
        for(int i=0;i<count;++i)input[i]=(std::uint32_t(i)+1)*16777619u;
        for(int pos=0;pos<p.count;pos+=stripe) {
            int n=p.amount(pos);
            check(n>=1&&n<=256&&pos+n<=p.count);
            if(n!=stripe)++partial;
            for(int rank:{0,1})for(int j=0;j<n;++j)
                stage.at(rank*n+j)=input.at(p.start(rank)+pos+j);
            for(int rank:{0,1}){
                const int skip=p.omit(rank,pos);
                check(skip>=0&&skip<n&&skip<=1);
                if(skip){check(rank==1&&pos==0&&count%2==1);++duplicates;}
                for(int j=skip;j<n;++j){
                    auto dst=p.start(rank)+pos+j;
                    check(!output.at(dst));
                    output.at(dst)=stage.at(rank*n+j);
                }
            }
        }
        check(input==output);
        ++tests;rows+=count;
    }
    check(!irregular(std::numeric_limits<int>::max())&&!plan(std::numeric_limits<int>::min()).count);
    check(policy(true,false)>65535u && policy(true,true)>policy(true,false)&&!policy(false,true));
    std::cout<<tests<<" sizes, "<<rows<<" rows, "<<duplicates<<" shared boundaries, "<<partial<<" partial stripes\n";
}
