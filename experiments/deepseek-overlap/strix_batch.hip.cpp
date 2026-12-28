// SPDX-License-Identifier: MIT
#include <hip/hip_runtime.h>
#include "strix_batch.hpp"
#include <cmath>

namespace strix_batch {
namespace {
// The preparation step extracts the upstream sample functions and makes
// their three entry points callable from device code. Arithmetic is unchanged.
#include "strix_rows.inc"

static_assert(sizeof(SampleScratch)*max_rows+sizeof(ds41_v41_sample_result)*max_rows<=workspace);
static_assert(sizeof(SampleScratch)%alignof(ds41_v41_sample_result)==0);
__global__ void __launch_bounds__(kSampleThreads)
maxima(const float* logits,uint32_t n,SampleScratch* s) {
    const auto row=blockIdx.y;
    sample_max_kernel(logits+uint64_t(row)*n,nullptr,n,s+row);
}
__global__ void __launch_bounds__(kSampleThreads)
sums(const float* logits,uint32_t n,float temperature,SampleScratch* s) {
    const auto row=blockIdx.y;
    sample_sum_kernel(logits+uint64_t(row)*n,nullptr,n,temperature,s+row);
}
__global__ void __launch_bounds__(kSampleThreads)
picks(const float* logits,uint32_t n,const ds41_v41_proposal* q,uint32_t proposals,
      float temperature,Uniforms u,SampleScratch* s,ds41_v41_sample_result* results) {
    const auto row=blockIdx.y;
    sample_pick_kernel(logits+uint64_t(row)*n,nullptr,n,row<proposals?q+row:nullptr,
                       temperature,u.values[row],u.values[row+1],s+row);
    if(threadIdx.x==0)results[row]=s[row].result;
}
} // namespace

int select(const float* logits,uint32_t vocab,const ds41_v41_proposal* proposals,
           uint32_t rows,bool bonus,float temperature,Uniforms draws,void* scratch,
           ds41_v41_sample_result* out) {
    if(!logits || !proposals || !out || !scratch || rows<2 || rows>max_rows ||
       (!bonus && rows==max_rows) || !vocab || vocab>kSampleBlocks*kSampleThreads*kSamplePer ||
       !(temperature>0.F) || !std::isfinite(temperature))return 1;
    auto* s=static_cast<SampleScratch*>(scratch);
    auto* output=reinterpret_cast<ds41_v41_sample_result*>(s+max_rows);
    const dim3 grid(kSampleBlocks,rows);
    maxima<<<grid,kSampleThreads>>>(logits,vocab,s);
    sums<<<grid,kSampleThreads>>>(logits,vocab,temperature,s);
    picks<<<dim3(1,rows),kSampleThreads>>>(logits,vocab,proposals,rows-uint32_t(bonus),
                                          temperature,draws,s,output);
    if(hipGetLastError()!=hipSuccess)return 1;
    return hipMemcpy(out,output,rows*sizeof(*out),hipMemcpyDeviceToHost)==hipSuccess?0:1;
}
} // namespace strix_batch
