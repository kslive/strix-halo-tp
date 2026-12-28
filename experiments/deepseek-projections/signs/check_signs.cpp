// SPDX-License-Identifier: MIT
#include "strix_signs.hpp"
#include <cstdio>
#include <initializer_list>
static constexpr uint8_t table[] = {
#include "entries.inc"
};
static_assert(sizeof(table)==128);
int main() {
    for (unsigned i=0; i!=128; ++i) {
        const auto v=strix_signs::expand(i);
        if (v!=table[i] || (v&127u)!=i || __builtin_parity(v)) return 1;
    }
    for (unsigned q=0; q!=65536; ++q)
        if (strix_signs::expand(q>>9)!=table[q>>9]) return 2;
    for (unsigned r=0; r!=4; ++r) for (unsigned x=0; x!=128; ++x) {
        const unsigned f=7*r;
        for (auto mask:{0u,~0u,0xa5a5a5a5u,0x55555555u}) {
            const unsigned aux=(mask & ~(127u<<f)) | (x<<f);
            if (strix_signs::expand((aux>>f)&127u)!=table[x]) return 3;
        }
    }
    std::puts("ok 128 entries 65536 IQ2_XS words 2048 packed fields");
}
