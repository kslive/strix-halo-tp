#include "strix_kda.hpp"
#include <cstdio>
#include <limits>
#include <string>
#include <vector>

using namespace strix_kda;
int main() {
    static_assert(mib(nullptr) == -1 && mib("") == -1);
    static_assert(mib("0") == 0 && mib("08") == -1 && mib("9") == -1 && mib("4x") == -1);
    static_assert(choose_step(nullptr)==0 && choose_groups(nullptr)==160);
    static_assert(choose_step("1")==1 && choose_step("2")==2 && choose_step("4")==4);
    static_assert(choose_step("8")==8 && choose_step("3")==0 && choose_step("2x")==0);
    static_assert(choose_groups("20")==20 && choose_groups("40")==40 && choose_groups("80")==80);
    static_assert(choose_groups("10")==10 && choose_groups("100")==160 && choose_groups("40x")==160);
    static_assert(limit(8,3*MiB,10*MiB)==8*MiB && limit(0,3*MiB,4*MiB)==0);
    static_assert(limit(-1,3*MiB,10*MiB)==3*MiB && limit(9,3*MiB,30)==30);
    constexpr auto max = std::numeric_limits<unsigned>::max();
    static_assert(samples(max,8)==max/8+1 && samples(max,1)==max && samples(max,0)==0);
    unsigned checks = 0, grids = 0;
    for (int m = -1; m <= 9; ++m) {
        const auto text = std::to_string(m);
        if (mib(text.c_str()) != (m >= 0 && m <= 8 ? m : -1)) return 1;
        for (auto slab : {std::size_t{0},std::size_t{15},std::size_t{16},MiB-1,MiB,MiB+1,3*MiB,8*MiB,12*MiB}) {
            const auto v = limit(m,3*MiB,slab);
            if (v>slab || v>8*MiB || (m==0 && v)) return 2;
            ++checks;
        }
    }
    for (unsigned step : {1u,2u,4u,8u})
        for (unsigned blocks : {10u,20u,40u,80u,160u})
            for (unsigned n : {0u,1u,2u,3u,7u,2560u,40959u,40960u,40961u,196608u,524287u,524288u}) {
                std::vector<unsigned char> hits(n);
                unsigned size = 256*blocks;
                for (unsigned i=0; i<size; ++i)
                    for (auto k=i; k<samples(n,step); k+=size) {
                        auto v=k*step;
                        if (v>=n || hits[v]++) return 3;
                    }
                for (unsigned i=0; i<n; ++i)
                    if (hits[i]!=unsigned(i%step==0)) return 4;
                ++grids;
            }
    std::printf("KDA caps %u, grids %u\n", checks, grids);
}
