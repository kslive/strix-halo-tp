// SPDX-License-Identifier: MIT
// Include after the Gufo model-pointer helpers. Buffers belong to the
// decoder and are only created outside of inference and graph capture.
#pragma once
namespace strix_dense {
inline void initialize(ds41_decoder* d) {
    auto& p = d->projection_plan;
    const auto* select = std::getenv("STRIX_DSPARK_DENSE");
    if (!select || !select[0] || select[1] ||
        (select[0] != '1' && select[0] != '2') || !d->engine->tp ||
        !d->engine->weights || DS41_N_LAYER != 40) return;
    p.mode = select[0] - '0';
    uint64_t want = 0;
    int hits[3]{};
    for (unsigned l=0; l<40; ++l) {
        const auto& layer = d->engine->weights->layer[l];
        const ds41_tensor* tensors[3] = {layer.attn_output_a, layer.attn_output_b, layer.attn_q_b};
        for (int j=0; j<3; ++j) {
            const auto* t = tensors[j];
            const auto& s = spec[j];
            if (!t || t->type != DS41_TENSOR_Q8_0 || t->dim[0] != s.cols ||
                t->elements != uint64_t(s.rows)*s.cols || t->bytes != s.bytes()) continue;
            const auto* src = dev(d,t);
            if (!src || (reinterpret_cast<uintptr_t>(src) & 1u)) continue;
            auto& slot=p.layer[l][j];
            slot.original=src;
            ++hits[j];
            if (p.mode == 2 && packing[j]) want+=s.bytes();
        }
    }
    void* scratch=nullptr;
    if (want && want <= (uint64_t(3)<<30) &&
        device_free_bytes() > want + (uint64_t(2)<<30)) {
        if (hipMalloc(&scratch,want)!=hipSuccess) {
            (void)hipGetLastError();
            scratch=nullptr;
        }
    }
    if (scratch) {
        d->allocations.push_back(scratch);
        uint64_t cursor=0;
        bool valid=true;
        for (auto& layer : p.layer) {
            for (int j=0; j<3; ++j) {
                auto& slot=layer[j];
                if (!slot.original || !packing[j]) continue;
                slot.layout=packing[j];
                slot.packed=static_cast<uint8_t*>(scratch)+cursor;
                cursor+=spec[j].bytes();
                if (cursor>want || encode(j,slot)!=0) valid=false;
            }
        }
        // Surface failures now, before any address can enter a graph.
        if (hipDeviceSynchronize()!=hipSuccess || cursor!=want || !valid) {
            for (auto& layer:p.layer) for(auto& slot:layer) {
                slot.packed=nullptr;
                slot.layout=0;
            }
            p.mode=1;
        }
        p.reserved=want;
    } else if (want) p.mode=1;
    std::fprintf(stderr,"strix_dense mode=%d shapes=%d,%d,%d bytes=%llu\n",
                 p.mode,hits[0],hits[1],hits[2],(unsigned long long)p.reserved);
}
inline int project(ds41_decoder* d, unsigned l, int j, const ds41_tensor* t,
                   const float* x, float* y, uint32_t n,
                   uint32_t m, uint32_t k, uint32_t group,
                   uint64_t stride, int slices) {
    auto& p=d->projection_plan;
    if (!p.mode || l>=40 || j<0 || j>=3 || n<1 || n>6 || n>d->decode_rows ||
        !t || !x || !y || d->lora || !d->engine->tp) return -1;
    const auto& s=spec[j];
    const auto& slot=p.layer[l][j];
    if (!slot.original || m!=s.rows || k!=s.cols || group!=s.group ||
        stride!=s.x_stride || slices!=int(s.slices) ||
        t->type!=DS41_TENSOR_Q8_0 || t->bytes!=s.bytes() ||
        slot.original!=dev(d,t)) return -1;
    const int rc=execute(j,int(n),slot,x,y);
    if (!rc) ++p.uses[j];  // submissions, not captured-graph replay counts
    return rc;
}
inline bool linear_or_original(ds41_decoder* d, unsigned l, int j, const ds41_tensor* t,
                               const float* x, float* y, uint32_t n) {
    if (d->projection_plan.mode && n && n<=6 && t && t->dim[0]) {
        const uint32_t k=uint32_t(t->dim[0]), m=uint32_t(t->elements/k);
        const int slices=gemv_slices(t->type,uint32_t(ds41_tensor_full_rows(t)),k);
        const int rc=project(d,l,j,t,x,y,n,m,k,m,k,slices);
        if (rc>=0) return rc==0;
    }
    return linear(d,t,x,y,n);
}
inline void report(const Plan& p) {
    if (p.mode) std::fprintf(stderr,"strix_dense submissions=%llu,%llu,%llu\n",
                             (unsigned long long)p.uses[0],(unsigned long long)p.uses[1],
                             (unsigned long long)p.uses[2]);
}
} // namespace strix_dense
