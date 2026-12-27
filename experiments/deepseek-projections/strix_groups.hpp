// SPDX-License-Identifier: MIT
// Optional bounded-width groups in the Gufo expert-plan layout.
// Include after the runtime's plan constants and launch helpers.
#pragma once
namespace strix_expert {
template <int Cap>
__global__ void split(const int32_t* __restrict__ ids, uint32_t slots,
                      int32_t* __restrict__ plan, uint32_t* done, uint32_t prior) {
    static_assert(Cap >= 1 && Cap <= kPlanCols);
    if (done) ds41_ticket_wait(done, prior);
    __shared__ int32_t values[kPlanSlots];
    __shared__ int32_t leader[kPlanSlots];
    __shared__ int32_t index[kPlanSlots];
    const int32_t i = static_cast<int32_t>(threadIdx.x);
    const int32_t n = static_cast<int32_t>(slots);
    if (i < n)
        values[i] = __hip_atomic_load(ids + i, __ATOMIC_RELAXED, __HIP_MEMORY_SCOPE_AGENT);
    __syncthreads();
    int32_t count = 0, pos = 0, first = i;
    if (i < n) {
        const auto id = values[i];
        for (int32_t j = 0; j < n; ++j) {
            if (values[j] == id) {
                if (j <= i && count % Cap == 0) first = j;
                pos += j < i;
                ++count;
            }
        }
        leader[i] = first;
    }
    __syncthreads();
    if (i < n && (first == i || i == n - 1)) {
        int32_t k = 0;
        for (int32_t j = 0; j < i; ++j) k += leader[j] == j;
        if (first == i) index[i] = k;
        if (i == n - 1) plan[0] = k + (first == i);
    }
    __syncthreads();
    if (i < n) {
        const auto id = values[i];
        auto* const out = plan + 1 + kPlanGroup * index[first];
        if (first == i) {
            out[0] = id;
            out[1] = count - pos < Cap ? count - pos : Cap;
        }
        out[2 + pos % Cap] = i;
        // Only used on the no-peel path. Retain the original singleton map.
        plan[1 + n * kPlanGroup + i] = count == 1 || id < 0 ? id : kSkipSlot;
    }
    if (done) ds41_ticket_post_group(done);
}
} // namespace strix_expert
