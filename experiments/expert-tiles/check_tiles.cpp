// SPDX-License-Identifier: MIT
#include "route_tiles.hpp"
#include <array>
#include <cstdio>
#include <cstdlib>
#include <vector>

#define CHECK(c) do { if (!(c)) { std::fprintf(stderr, "bad check at %d\n", __LINE__); std::exit(2); } } while (0)
int main(){
    using namespace strix_tiles;
    CHECK(parse("1", false)==Mode::on && parse("trace",false)==Mode::trace);
    CHECK(parse("1",true)==Mode::off && parse("trace",true)==Mode::off);
    CHECK(parse(nullptr,false)==Mode::off && parse("10",false)==Mode::off && parse("",false)==Mode::off);
    CHECK(wider(parse("wide",false)) && wider(parse("widetrace",false)));
    CHECK(!wider(parse("wide",true)) && !wider(parse("trace",false)));
    CHECK(log_mode(parse("widetrace",false)) && !log_mode(parse("wide",false)));
    struct Pipe { std::array<unsigned,3> wg_denoms{32,16,1}; } p{};
    struct Pair { unsigned align=32, narrow_n_max=2; Pipe * aligned=nullptr; };
    std::vector<Pair> v;
    CHECK(!available(v));
    v.resize(1);
    v.back().aligned=&p;
    CHECK(!available(v));
    v.resize(2);
    CHECK(!available(v));
    v.back().aligned=&p;
    CHECK(available(v) && !available(v,true));
    p.wg_denoms[0]=64;
    CHECK(!available(v) && available(v,true));
    p.wg_denoms[0]=32;
    v.back().align=16;
    CHECK(!available(v));
    v.back().align=32;
    v.back().narrow_n_max=1;
    CHECK(!available(v));
    v.back().narrow_n_max=2;
    for(auto & d:p.wg_denoms){
        ++d;CHECK(!available(v));--d;
    }
    ggml_tensor w{},x{},i{};
    w.ne[2]=256;w.ne[3]=1;
    x.type=GGML_TYPE_F32;x.ne[3]=1;
    i.type=GGML_TYPE_I32;i.ne[0]=8;i.ne[2]=i.ne[3]=1;
    i.nb[0]=4;i.nb[1]=32;
    unsigned included=0, excluded=0, malformed=0;
    for(unsigned n=0;n<=1024;++n) {
        CHECK(ordinary_width(n,false)==n);
        CHECK(ordinary_width(n,true)==(n<3?3:n));
        x.ne[2]=i.ne[1]=n;
        for(auto type:{GGML_TYPE_IQ1_M,GGML_TYPE_IQ2_XXS,GGML_TYPE_IQ1_S,GGML_TYPE_IQ2_XS,GGML_TYPE_IQ2_S,
                       GGML_TYPE_Q2_K,GGML_TYPE_IQ4_XS,GGML_TYPE_IQ3_S,GGML_TYPE_F32}){
            w.type=type;
            for(bool down:{true,false}) {
                x.ne[0]=w.ne[0]=down?1024:6144;
                w.ne[1]=down?6144:1024;
                x.ne[1]=down?8:1;
                const bool valid=n>=32 && n<=512 &&
                    (type==GGML_TYPE_IQ1_M || type==GGML_TYPE_IQ2_XXS || type==GGML_TYPE_IQ2_XS ||
                     (down && type==GGML_TYPE_IQ2_S && n<=256) || (!down && type==GGML_TYPE_IQ1_S));
                CHECK(eligible(&w,&x,&i)==valid);
                const bool accepts=valid || (down && type==GGML_TYPE_IQ2_S && n>=257 && n<=512);
                CHECK(eligible(&w,&x,&i,true)==accepts);
                if(!valid){++excluded;continue;}
                ++included;
                auto reject=[&](auto * field,auto value){
                    const auto original=*field;
                    *field=value;
                    CHECK(!eligible(&w,&x,&i));
                    *field=original;
                    ++malformed;
                };
                for(auto * t:{&w,&x,&i}) {
                    for(auto & len:t->ne) reject(&len,len+1);
                }
                reject(&w.type,GGML_TYPE_Q6_K);
                reject(&x.type,GGML_TYPE_F16);
                reject(&i.type,GGML_TYPE_F32);
                reject(&i.nb[0],8U);
                reject(&i.nb[1],31U);
                reject(&i.nb[1],33U);
                reject(&i.nb[1],65536U*4U);
                CHECK(!eligible(nullptr,&x,&i) && !eligible(&w,nullptr,&i) && !eligible(&w,&x,nullptr));
            }
        }
    }
    CHECK(included==7*481+225 && included+excluded==1025*9*2 && malformed==included*19);
    std::printf("tiles: %u accepted %u excluded %u malformed\n",included,excluded,malformed);
}
