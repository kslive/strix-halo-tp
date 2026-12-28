// SPDX-License-Identifier: MIT
#include <hip/hip_runtime.h>
#include "strix_overlap.hpp"
namespace strix_overlap {
// One 32-bit read per line. The unchanged receive path still owns all
// synchronization, deadlines and error checks. Never write into a window.
template<unsigned Step, bool Check>
__global__ __launch_bounds__(256) void touch(Read r, std::uint32_t total,
                                          const std::uint64_t* flag, std::uint64_t expected) {
    const unsigned start=(blockIdx.x*blockDim.x+threadIdx.x)*Step;
    const unsigned stride=gridDim.x*blockDim.x*Step;
    unsigned checksum=0;
    for (unsigned i=start;i<total;i+=2*stride) {
        if constexpr (Check) {
            if (__hip_atomic_load(flag,__ATOMIC_ACQUIRE,__HIP_MEMORY_SCOPE_SYSTEM)>=expected) break;
        }
        const auto* a=lookup(r,i);
        const auto* b=lookup(r,i+stride);
        unsigned x=0,y=0;
        if (a) __builtin_memcpy(&x,a,sizeof(x));
        if (b) __builtin_memcpy(&y,b,sizeof(y));
        checksum^=x^y;
    }
#if defined(__HIP_DEVICE_COMPILE__)
    // Make the loads observable to the compiler without a store or an atomic.
    asm volatile("" : : "v"(checksum));
#else
    (void)checksum;
#endif
}
bool enqueue(const Read& r, Policy p, const std::uint64_t* flag, std::uint64_t expected) {
    auto total=r.total();
    if (!total || total>10u*1024*1024 || !flag || !expected) return true;
    if (p.step==128) touch<128,true><<<48,256>>>(r,total,flag,expected);
    else if (p.until_ready) touch<64,true><<<64,256>>>(r,total,flag,expected);
    else touch<64,false><<<64,256>>>(r,total,flag,expected);
    return hipPeekAtLastError()==hipSuccess;
}
} // namespace strix_overlap
