// SPDX-License-Identifier: MIT
#pragma once
#include "strix_batch.hpp"
#include <cstdlib>

struct ds41_decoder;
namespace strix_batch {
bool select_resident(ds41_decoder* d,const ds41_v41_proposal* proposals,
                     uint32_t rows,bool bonus,float temperature,Uniforms draws,
                     ds41_v41_sample_result* out);
struct Prepared {
    ds41_v41_sample_result results[max_rows]{};
    Uniforms draws{};
    uint32_t size{};
    float temperature{};
    bool hit(uint32_t row,float t,double u,double v) const noexcept {
        return row<size && t==temperature && draws.values[row]==u && draws.values[row+1]==v;
    }
};
constexpr uint32_t length(unsigned mode,uint32_t m) noexcept {
    if(m<2 || m>max_rows)return 0;
    switch(mode) {
        case 1:return m;
        case 2:return m>3?3:m;
        case 3:return m>=3?m:0;
        case 4:return m>=4?m:0;
        default:return 0;
    }
}
inline unsigned mode() noexcept {
    static const unsigned n=[](){
        const auto* v=std::getenv("STRIX_DSPARK_BATCH");
        return v && v[0]>='1' && v[0]<='4' && !v[1]?unsigned(v[0]-'0'):0u;
    }();
    return n;
}
} // namespace strix_batch
