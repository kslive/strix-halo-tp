// SPDX-License-Identifier: MIT
#pragma once
#include "ds41_v41.h"
#include <cstddef>
#include <cstdint>

namespace strix_batch {
constexpr std::uint32_t max_rows=6;
constexpr std::size_t workspace=(max_rows+1)*DS41_V41_SAMPLE_SCRATCH_BYTES;
// Uniform i is consumed if and only if all earlier proposals were accepted.
// A rejection may consume the following value and ends this step.
struct Uniforms {
    double values[max_rows+1]{};
};

int select(const float* logits,std::uint32_t vocab,const ds41_v41_proposal* proposals,
           std::uint32_t rows,bool bonus,float temperature,Uniforms draws,void* scratch,
           ds41_v41_sample_result* out);
} // namespace strix_batch
