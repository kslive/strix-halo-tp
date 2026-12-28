#include "strix_hint.hpp"
#include <algorithm>
#include <array>
#include <cstdio>
#include <vector>

int main() {
    using namespace strix_hint;
    static_assert(step(nullptr)==0 && step("")==0 && step("0")==0 && step("9")==0);
    static_assert(step("18")==0 && step("4")==4 && step("2")==2);
    static_assert(step("8")==8 && step("1")==1);
    static_assert(groups(nullptr)==40 && groups("10")==10 && groups("20")==20);
    static_assert(groups("80")==80 && groups("80x")==40 && groups("")==40);
    static_assert(budget("",1)==1 && budget("9",1)==1 && budget("3",1)==(3u<<20));
    static_assert(budget("10",2)==2 && budget("8",1)==(8u<<20));
    unsigned cases = 0;
    for (unsigned step_size : {1u, 2u, 4u, 8u}) {
        for (unsigned n = 0; n <= 524288; ++n) {
            unsigned k = samples(n, step_size);
            if ((k && (k - 1) * step_size >= n) || k * step_size < n) return 2;
            ++cases;
        }
        for (unsigned blocks : {10u, 20u, 40u, 80u}) {
            for (unsigned n : {1u,3u,7u,32u,257u,2559u,2560u,2561u,65535u,
                               131072u,196608u,393216u,524287u,524288u}) {
                std::vector<unsigned char> seen(n);
                unsigned stride = 256 * blocks;
                for (unsigned i = 0; i < stride; ++i)
                    for (auto k = i; k < samples(n, step_size); k += stride) {
                        auto j = k * step_size;
                        if (j >= n || seen[j]++) return 3;
                    }
                for (unsigned i = 0; i < n; ++i)
                    if (seen[i] != unsigned(i % step_size == 0)) return 4;
            }
        }
    }
    std::printf("range checks %u, grid checks 224\n",cases);
}
