// Optional, lossy Qwen3.5-397B dense projection experiment.
// The five original shards stay read-only. The output has no expert weights.
#ifdef NDEBUG
#error "Run the converter with assertions enabled"
#endif
#include "ggml.h"
#include "gguf.h"
#include <algorithm>
#include <cassert>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fcntl.h>
#include <filesystem>
#include <map>
#include <string>
#include <vector>
#include <unistd.h>
namespace fs = std::filesystem;
using Bytes = std::vector<uint8_t>;

template<int bits> static void pack(const uint8_t *src, uint8_t *dst) {
    constexpr int half = 1 << (bits - 1);
    ggml_fp16_t raw;
    std::memcpy(&raw, src, 2);
    const float d = ggml_fp16_to_fp32(raw);
    assert(std::isfinite(d));
    const auto *q = reinterpret_cast<const int8_t *>(src + 2);
    float peak = 0;
    for (int j=0; j<32; ++j) peak=std::max(peak, std::abs(float(q[j])));
    if (!d || !peak) {
        std::memset(dst, 0, bits == 4 ? 18 : 22);
        return;
    }
    // Fit signed, zero-centred codes. The asymmetric range can favor either
    // orientation. Search both signs and two starting scales in Q8 units.
    float best = -1;
    ggml_fp16_t scale = 0;
    int codes[32]{};
    for (int k=0; k<4; ++k) {
        float s = (k & 1 ? -1.f : 1.f) * (k & 2 ? .86f : 1.f) * peak / half;
        for (int step=0; step<3; ++step) {
            const float inv = 1.f/s;
            int xy=0, yy=0;
            int candidate[32];
            for (int j=0; j<32; ++j) {
                int y = int(std::nearbyint(q[j]*inv));
                candidate[j]=y=std::clamp(y,-half,half-1);
                xy += q[j]*y;
                yy += y*y;
            }
            if (!yy || !xy) break;
            s=float(xy)/yy;
            auto stored=ggml_fp32_to_fp16(d*s);
            const float exact=ggml_fp16_to_fp32(stored)/d;
            const float score=2*exact*xy - exact*exact*yy;
            if (std::isfinite(score) && score>best) {
                scale=stored;
                best=score;
                for (int j=0; j<32; ++j) codes[j]=candidate[j]+half;
            }
        }
    }
    assert(best>=0);
    std::memcpy(dst,&scale,2);
    uint8_t *lo=dst+(bits==4 ? 2 : 6);
    uint32_t high=0;
    for (int j=0; j<16; ++j) {
        lo[j]=uint8_t((codes[j]&15) | ((codes[j+16]&15)<<4));
        if constexpr(bits==5) {
            high |= uint32_t(codes[j]>>4)<<j;
            high |= uint32_t(codes[j+16]>>4)<<(j+16);
        }
    }
    if constexpr(bits==5) std::memcpy(dst+2,&high,4);
}
struct Stats { double squared=0, error=0; size_t bytes=0; };
template<int bits> static Stats convert(const Bytes &src,Bytes &dst) {
    constexpr int width=bits==4 ? 18 : 22;
    constexpr auto type=bits==4 ? GGML_TYPE_Q4_0 : GGML_TYPE_Q5_0;
    const auto from=ggml_get_type_traits(GGML_TYPE_Q8_0)->to_float;
    const auto to=ggml_get_type_traits(type)->to_float;
    assert(src.size()%34==0 && from && to);
    dst.resize(src.size()/34*width);
    double energy=0, err=0;
    #pragma omp parallel for reduction(+:energy,err) schedule(static)
    for (int64_t block=0; block<int64_t(src.size()/34); ++block) {
        const auto *in=src.data()+block*34;
        auto *out=dst.data()+block*width;
        pack<bits>(in,out);
        float x[32], y[32];
        from(in,x,32);
        to(out,y,32);
        for (int j=0; j<32; ++j) {
            double e=double(y[j])-x[j];
            energy+=double(x[j])*x[j];err+=e*e;
        }
    }
    assert(std::isfinite(energy) && std::isfinite(err));
    return {energy,err,src.size()};
}
static void self_test() {
    // Includes zeros, signed scales, outliers, both halves of a Q5 block.
    Bytes src(34*1024),dst;
    for (int i=0;i<1024;++i) {
        auto d=ggml_fp32_to_fp16(i==0 ? 0.f : (i%2 ? -.003f : .002f));
        std::memcpy(&src[34*i],&d,2);
        for (int j=0; j<32; ++j) {
            int value=i==1 ? 0 : (i+j*37)%255-127;
            src[34*i+2+j]=uint8_t(value);
        }
    }
    auto x=convert<4>(src,dst);assert(dst.size()==18*1024);
    auto y=convert<5>(src,dst);assert(dst.size()==22*1024);
    assert(x.squared>0 && y.squared>0 && x.error/x.squared<.02 && y.error/y.squared<.004);
    assert(y.error<x.error);
    std::printf("PASS synthetic %.6f %.6f\n",std::sqrt(x.error/x.squared),std::sqrt(y.error/y.squared));
}
struct Input { int shard; std::string name; size_t offset,bytes; };
int main(int argc,char **argv) {
    assert(argc==2 || argc==4);
    auto *out=ggml_init({size_t(8)<<20,nullptr,true});assert(out);
    self_test();
    if (argc==2) {assert(std::string(argv[1])=="check");ggml_free(out);return 0;}
    const fs::path root=argv[1],dest=argv[2];
    const std::string kind=argv[3];
    assert(kind=="q4_0" || kind=="q5_0");
    const auto type=kind=="q4_0" ? GGML_TYPE_Q4_0 : GGML_TYPE_Q5_0;
    auto *h=gguf_init_empty();assert(h);
    gguf_set_val_u32(h,"strix.dense.version",1);
    gguf_set_val_u32(h,"strix.dense.type",uint32_t(type));
    const std::vector<std::string> files = {"UD-IQ4_XS/Qwen3.5-397B-A17B-UD-IQ4_XS-00001-of-00005.gguf",
        "UD-IQ4_XS/Qwen3.5-397B-A17B-UD-IQ4_XS-00002-of-00005.gguf",
        "UD-IQ4_XS/Qwen3.5-397B-A17B-UD-IQ4_XS-00003-of-00005.gguf",
        "UD-IQ4_XS/Qwen3.5-397B-A17B-UD-IQ4_XS-00004-of-00005.gguf",
        "UD-IQ4_XS/Qwen3.5-397B-A17B-UD-IQ4_XS-00005-of-00005.gguf"};
    const std::vector<uint64_t> sizes = {10943552ULL,48989443648ULL,49973335008ULL,49116646848ULL,41645081888ULL};
    std::vector<Input> inputs;
    std::map<std::string,int> names;
    size_t read_size=0;
    for (int part=0;part<5;++part) {
        const auto path=root/files[part];
        assert(fs::is_regular_file(path)&&fs::file_size(path)==sizes[part]);
        ggml_context *ctx=nullptr;
        auto *hsrc=gguf_init_from_file(path.c_str(),{true,&ctx});assert(hsrc && ctx);
        for (auto *t=ggml_get_first_tensor(ctx);t;t=ggml_get_next_tensor(ctx,t)) {
            const std::string name=t->name;
            if (name.rfind("blk.",0)!=0 || t->type!=GGML_TYPE_Q8_0 || ggml_nelements(t)<=2000000) continue;
            const auto leaf=name.substr(name.find('.',4)+1);
            ++names[leaf];
            assert(t->ne[2]==1 && t->ne[3]==1 && t->ne[0]%256==0 && t->ne[1]%256==0);
            auto i=gguf_find_tensor(hsrc,name.c_str());assert(i>=0);
            auto off=gguf_get_data_offset(hsrc)+gguf_get_tensor_offset(hsrc,i);
            const auto bytes=ggml_nbytes(t);
            assert(bytes<128*1024*1024 && off<=sizes[part]-bytes);
            inputs.push_back({part,name,off,bytes});read_size+=bytes;
            auto *p=ggml_new_tensor_2d(out,type,t->ne[0],t->ne[1]);
            ggml_set_name(p,t->name);
            gguf_add_tensor(h,p);
        }
        ggml_free(ctx);gguf_free(hsrc);
    }
    const std::map<std::string,int> expected = {{"attn_gate.weight",45},
        {"attn_qkv.weight",45},
        {"ffn_down_shexp.weight",60},
        {"ffn_gate_shexp.weight",60},
        {"ffn_up_shexp.weight",60},
        {"ssm_out.weight",45},
        {"attn_k.weight",15},
        {"attn_output.weight",15},
        {"attn_q.weight",15},
        {"attn_v.weight",15}};
    assert(names==expected && inputs.size()==375 && read_size==8088453120ULL);
    assert(fs::space(dest.parent_path()).available>16ULL*1024*1024*1024);
    int fd=open(dest.c_str(),O_WRONLY|O_EXCL|O_CREAT|O_NOFOLLOW,0600);assert(fd>=0);
    FILE *w=fdopen(fd,"wb");assert(w && gguf_write_to_file_ptr(h,w,true));
    const size_t base=ftello(w);
    assert(base==gguf_get_meta_size(h));
    FILE *r=nullptr;
    int previous=-1;
    Bytes src,dst;
    std::map<std::string,Stats> stats;
    for (size_t j=0; j<inputs.size(); ++j) {
        const Input &item=inputs[j];
        if (previous!=item.shard) {
            if (r) assert(!fclose(r));
            r=fopen((root/files[item.shard]).c_str(),"rb");assert(r);previous=item.shard;
        }
        src.resize(item.bytes);
        assert(!fseeko(r,item.offset,SEEK_SET));
        assert(fread(src.data(),1,src.size(),r)==src.size());
        posix_fadvise(fileno(r),item.offset,item.bytes,POSIX_FADV_DONTNEED);
        auto result=type==GGML_TYPE_Q4_0 ? convert<4>(src,dst) : convert<5>(src,dst);
        assert(result.squared>0 && result.error/result.squared < .05);
        auto &v=stats[item.name.substr(item.name.find('.',4)+1)];
        v.squared+=result.squared;v.error+=result.error;v.bytes+=result.bytes;
        assert(gguf_get_tensor_size(h,j)==dst.size());
        assert(size_t(ftello(w))==base+gguf_get_tensor_offset(h,j));
        assert(fwrite(dst.data(),1,dst.size(),w)==dst.size());
        if (j%25==24) {
            assert(!fflush(w) && !fdatasync(fd));
            posix_fadvise(fd,0,ftello(w),POSIX_FADV_DONTNEED);
            std::printf("converted %zu/375\n",j+1);std::fflush(stdout);
        }
    }
    const size_t length=ftello(w);
    assert(length==base+read_size/34*(kind=="q4_0"?18:22));
    assert(!fclose(r));assert(!fflush(w));assert(!fsync(fd));assert(!fclose(w));
    gguf_free(h);ggml_free(out);
    for (const auto &kv:stats) {
        auto &v=kv.second;
        std::printf("REL_RMS %s %zu %.7f\n",kv.first.c_str(),v.bytes,std::sqrt(v.error/v.squared));
    }
    std::printf("DONE %s %zu\n",kind.c_str(),length);
}
