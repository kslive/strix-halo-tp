// SPDX-License-Identifier: MIT
// TP=2, top-6 experts. Reuse activations in registers across the two
// projections, or let the compiler issue the original loads. The host
// supplies the ordinary expert plan. No persistent storage is needed.
#pragma once
namespace strix_moe {
template<int T, bool Gate, int W, int U, int C, bool XReg, bool Decode = false>
__global__ void __launch_bounds__(W * 32)
project(const uint8_t* __restrict__ weight, const uint8_t* __restrict__ up,
        const float* __restrict__ scales, const int32_t* __restrict__ plan,
        uint32_t slots, const float* __restrict__ x, float* __restrict__ y,
        int zero_dropped, float limit) {
    using F = Format<T>;
    static_assert(!F::kIq1Grid && !(Decode && XReg));
    constexpr int M = Gate ? 1152 : 2560, K = Gate ? 5120 : 2304;
    constexpr int rows = W * 4, blocks = K / 256, bytes = F::kBlockBytes;
    static_assert(blocks % U == 0 && M % rows == 0);
    const int tid = threadIdx.x;
    const int t = tid % 8;
    const int row = blockIdx.x * rows + tid / 8;
    if (int(blockIdx.y) >= plan[0]) return;
    const int32_t* g = plan + 1 + blockIdx.y * kPlanGroup;
    const int id = g[0];
    if (id < 0) {
        // A dropped group can exceed both the input width and kPlanCols.
        // Look up its entire membership using the per-slot copy of its id.
        if (zero_dropped && id != kSkipSlot && tid < rows) {
            const int32_t* ids = plan + 1 + slots * kPlanGroup;
            for (uint32_t j = 0; j < slots; ++j)
                if (ids[j] == id) y[j * M + blockIdx.x * rows + tid] = 0.f;
        }
        return;
    }
    const int count = g[1];
    if (count < 1 || count > kPlanCols) return;
    __shared__ uint32_t table[F::kIq2Words ? F::kIq2Words : 1];
    __shared__ uint8_t signs[F::kIq2Words ? 128 : 1];
    if constexpr (F::kIq2Words) {
        StageIq2<T>(table, signs);
        __syncthreads();
    }
    const Iq2Tab tab{table, signs};
    const uint64_t base = (uint64_t(id) * M + row) * (blocks * bytes);
    const float* lane = x + 32 * t;
    // Keep at most C outputs live. The last chunk may be incomplete.
#pragma clang loop unroll(disable)
    for (int first = 0; first < count; first += C) {
        int n = count - first;
        n = n < C ? n : C;
        uint32_t offset[C];
        float a[C]{}, b[C]{};
#pragma unroll
        for (int c = 0; c < C; ++c) {
            const uint32_t slot = c < n ? uint32_t(g[2 + first + c]) : 0;
            offset[c] = (Gate ? slot / 6 : slot) * K;
        }
#pragma clang loop unroll(disable)
        for (int j = 0; j < blocks; j += U) {
            typename F::Raw raw[U], paired[Gate ? U : 1];
#pragma unroll
            for (int u = 0; u < U; ++u) {
                const auto p = base + (j + u) * bytes;
                raw[u] = F::Load(weight + p, t);
                if constexpr (Gate) paired[u] = F::Load(up + p, t);
            }
#pragma unroll
            for (int u = 0; u < U; ++u) {
                const float* const inp = lane + (j + u) * 256;
                if constexpr (Decode) {
                    const auto decoded = F::Decode(raw[u], t, nullptr, tab);
#pragma unroll
                    for (int c = 0; c < C; ++c) {
                        if (c >= n) break;
                        a[c] = F::AccDecoded(a[c], decoded, t, inp + offset[c]);
                    }
                    if constexpr (Gate) {
                        const auto d_up = F::Decode(paired[u], t, nullptr, tab);
#pragma unroll
                        for (int c = 0; c < C; ++c) {
                            if (c >= n) break;
                            b[c] = F::AccDecoded(b[c], d_up, t, inp + offset[c]);
                        }
                    }
                } else {
#pragma unroll
                    for (int c = 0; c < C; ++c) {
                        if (c >= n) break;
                        const float* z = inp + offset[c];
                        if constexpr (XReg) {
                            float xr[32];
#pragma unroll
                            for (int i = 0; i < 32; i += 4) {
                                const float4 v = *reinterpret_cast<const float4*>(z + i);
                                xr[i] = v.x; xr[i + 1] = v.y;
                                xr[i + 2] = v.z; xr[i + 3] = v.w;
                            }
                            a[c] = F::AccR(a[c], raw[u], t, xr, nullptr, tab);
                            if constexpr (Gate)
                                b[c] = F::AccR(b[c], paired[u], t, xr, nullptr, tab);
                        } else {
                            a[c] = F::Acc(a[c], raw[u], t, z, nullptr, tab);
                            if constexpr (Gate)
                                b[c] = F::Acc(b[c], paired[u], t, z, nullptr, tab);
                        }
                    }
                }
            }
        }
#pragma unroll
        for (int c = 0; c < C; ++c) {
            if (c >= n) break;
#pragma unroll
            for (int delta = 4; delta; delta /= 2) {
                a[c] += __shfl_xor(a[c], delta, 32);
                if constexpr (Gate) b[c] += __shfl_xor(b[c], delta, 32);
            }
            if (t == 0) {
                const int slot = g[2 + first + c];
                float value = a[c];
                if constexpr (Gate) {
                    float gate=value, uv=b[c];
                    if (limit>0.f) {
                        uv=fminf(fmaxf(uv,-limit),limit);
                        gate=fminf(gate,limit);
                    }
                    const float hidden=gate/(1.f+expf(-gate))*uv;
                    value=scales ? scales[slot]*hidden : hidden;
                }
                y[slot * M + row] = value;
            }
        }
    }
}
} // namespace strix_moe
