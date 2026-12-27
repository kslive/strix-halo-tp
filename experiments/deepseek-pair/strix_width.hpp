// Greedy TP2 only. The target still verifies every draft, and retains
// ownership of the sampled token, the commit position and the RNG.
#pragma once
#include <algorithm>
#include <cstdint>
#include <cstdlib>
namespace strix_width {
inline unsigned mode() {
    static const unsigned value = []() -> unsigned {
        const char* v = std::getenv("STRIX_DSPARK_WIDTH");
        return v && v[0] >= '1' && v[0] <= '5' && !v[1] ? unsigned(v[0] - '0') : 0u;
    }();
    return value;
}
inline std::uint32_t choose(unsigned mode, const float* confidence,
                            std::uint32_t limit, float* benefit) {
    // Measured mean target times on TP2, indexed by draft count.
    // 0 is an anchor alone. The extra 5 ms pays for the drafter pass.
    constexpr float verify[] = {40.9f,48.6f,55.0f,60.8f,67.6f,74.9f};
    constexpr float draft = 5.05f;
    *benefit = 0.f;
    if (!confidence || !limit || limit > 5 || mode == 0 || mode > 5) return 0;
    float reach = 1.f, expected = 1.f;
    std::uint32_t selected = 0;
    float best = 1.f/(verify[0]+draft);
    for(std::uint32_t i=1;i<=limit;++i){
        const float q = confidence[i-1];
        if(!(q>=0.f && q<=1.f))break;
        reach *= q;
        expected += reach;
        // Marginal time prices for a global target of 37 and 29 tok/s.
        const float slope = mode==2 ? .037f : .029f;
        const float score = (mode==2 || mode==5) ?
            (expected-1.f)-slope*(verify[i]-verify[0]) :
            expected/(verify[i]+draft);
        if(i==1 && (mode==2 || mode==5)) best=0.f;
        if(score>best || mode==3 || (mode==4 && i<=2)){
            best=score;
            selected=i;
            *benefit=std::max(0.f, expected*verify[0]-verify[i]);
        }
    }
    return selected;
}
}
