// SPDX-License-Identifier: MIT
#pragma once
#include <cstdint>
#include <cstdlib>

namespace strix_mass {
constexpr unsigned parse(const char* x) noexcept {
    return x && x[0]>='0' && x[0]<='7' && !x[1] ? static_cast<unsigned>(x[0]-'0') : 0u;
}

inline unsigned mode() noexcept {
    static const unsigned value=parse(std::getenv("STRIX_DSPARK_MASS"));
    return value;
}

// A prefix chosen only from the draft distribution, before target evaluation.
// Never use the sampled candidate, timing, rank load or the accept/reject draw.
// The verifier retains the original probabilities and residual correction.
constexpr std::uint32_t prefix(unsigned mode,const float* top,std::uint32_t count,
                               float stock) noexcept {
    if(!top || count>5)return 0;
    constexpr float constant[]{0.F,0.15F,0.30F,0.45F,0.75F,0.85F,0.F};
    constexpr float rising[]{0.20F,0.30F,0.45F,0.60F,0.75F};
    std::uint32_t keep=0;
    for(;keep<count;++keep) {
        const float minimum=mode==7?rising[keep]:
            (mode>=1 && mode<=6?constant[mode]:stock);
        if(!(top[keep]>=minimum && top[keep]<=1.F))break;
    }
    return keep;
}
} // namespace strix_mass
