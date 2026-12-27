// Convert only auxiliary tensors that the Gufo MoE runtime can't import.
// The routed model stays in its native format and never enters this function.
#include <ggml.h>
#include <algorithm>
#include <cstdint>
#include <cstring>
#include <cmath>
#include <vector>
extern "C" int fast_convert(int type, int target, int64_t n, const uint8_t* src, uint8_t* dst, double* errors) {
    if (type<0 || type >= GGML_TYPE_COUNT || n<=0 || n>33554432 || (n&31) || (target!=0 && target!=8)) return -1;
    auto s=ggml_get_type_traits(static_cast<ggml_type>(type));
    auto d=ggml_get_type_traits(static_cast<ggml_type>(target));
    if (!s || !d || !s->to_float || n%s->blck_size) return -2;
    std::vector<float> f(n), back(n);
    s->to_float(src,f.data(),n);
    if(target==GGML_TYPE_F32){
        std::memcpy(dst,f.data(),n*sizeof(float));
        std::memcpy(back.data(),f.data(),n*sizeof(float));
    }else if(type==GGML_TYPE_Q2_0){
        if(s->blck_size!=64 || s->type_size!=18 || d->type_size!=34) return -3;
        for(int64_t i=0;i<n/64;++i){
            const auto* b=src+18*i;
            for(int j=0;j<2;++j){
                auto* y=dst+68*i+34*j;
                std::memcpy(y,b,2);
                for(int l=0;l<32;++l)
                    y[l+2]=uint8_t(((b[2+j*8+l/4]>>(2*(l%4)))&3)-1);
            }
        }
        d->to_float(dst,back.data(),n);
    }else{
        if(!d->from_float_ref || !d->to_float)return -4;
        d->from_float_ref(f.data(),dst,n);
        d->to_float(dst,back.data(),n);
    }
    double src2=0,e2=0,amax=0;
    for(int64_t i=0;i<n;++i){
        double x=f[i], y=back[i], z=std::abs(x-y);
        if(!std::isfinite(z))return -5;
        src2+=x*x;e2+=z*z;amax=std::max(amax,z);
    }
    if ((target==GGML_TYPE_F32 || type==GGML_TYPE_Q2_0) && e2!=0)return -6;
    if (e2>0.0004*src2)return -7;
    errors[0]+=src2;errors[1]+=e2;errors[2]=std::max(errors[2],amax);
    return 0;
}

// The native reader allocates in whole blocks, using this exact copy of ggml.
extern "C" int fast_layout(int type, uint64_t* block, uint64_t* bytes) {
    if (!block || !bytes || type < 0 || type >= GGML_TYPE_COUNT) return -1;
    auto traits = ggml_get_type_traits(static_cast<ggml_type>(type));
    if (!traits || traits->blck_size <= 0 || !traits->type_size) return -2;
    *block = traits->blck_size;
    *bytes = traits->type_size;
    return 0;
}

extern "C" int fast_checked(int type, int target, int64_t n, const uint8_t* src, uint64_t nr,
                             uint8_t* dst, uint64_t nw, double* errors) {
    uint64_t a, b, c, d;
    if (!src || !dst || !errors || n <= 0 || n > (1 << 22) ||
        fast_layout(type, &a, &b) || fast_layout(target, &c, &d) ||
        n % a || n % c || (n / a) * b != nr || (n / c) * d != nw) return -8;
    try {
        return fast_convert(type, target, n, src, dst, errors);
    } catch (...) {
        return -9;
    }
}
