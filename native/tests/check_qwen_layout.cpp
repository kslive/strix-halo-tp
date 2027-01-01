// SPDX-License-Identifier: MIT
#include "../../experiments/paired-rows/layout.hpp"
#include <cstdio>
#include <cstdlib>
using namespace qrows_proof;
void require(bool v){if(!v)std::abort();}
template<unsigned E> void check(){
    std::array<Shape,3> list={{{Shape::down,1310720,90,42,48},{Shape::gate,512,230400,42,48},{Shape::up,512,230400,42,48}}};
    constexpr auto valid=Counts{144,144u*((E+1)/2),16986931200ULL/8*E,16986931200ULL};
    unsigned refused=0,accepted=0;
    do{
        require(inspect<E>(list)==valid);++accepted;
        auto reject=[&](auto q){require(inspect<E>(q)==Counts{});++refused;};
        reject(std::span(list).first(2));
        for(size_t j=0;j<list.size();++j){
            auto altered=list; altered[j].mode=list[(j+1)%3].mode;
            reject(altered);
            for(auto key:{&Shape::rows,&Shape::bytes_per_row,&Shape::quant,&Shape::copies}){
                const auto n=list[j].*key;
                for(auto v:std::array<u64,4>{n-1,n+1,0,UINT64_MAX}){
                    auto changed=list;
                    changed[j].*key=v;
                    reject(changed);
                }
            }
        }
    }while(std::next_permutation(list.begin(),list.end(),[](Shape a,Shape b){return a.mode<b.mode;}));
    require(accepted==6&&refused==312);
    std::printf("%u/8: %u valid, %u refused, %llu messages, %llu out of %llu bytes\n",
        E,accepted,refused,(unsigned long long)valid.messages,(unsigned long long)valid.bytes,(unsigned long long)valid.total);
}
int main(){check<3>();check<5>();check<7>();}
