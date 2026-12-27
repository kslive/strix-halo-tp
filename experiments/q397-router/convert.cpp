// Optional exact storage for Qwen3.5-397B router weights.
// Output is created only after all 60 F32 arrays pass the bitwise checks.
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

static bool narrow(uint32_t word, uint16_t &out) {
    if ((word & 65535u) || (word & 0x7f800000u) == 0x7f800000u) return false;
    out = uint16_t(word >> 16);
    return (uint32_t(out) << 16) == word;
}
static void self_test() {
    uint16_t dest;
    size_t converted=0;
    for (uint32_t i=0; i<65536; ++i) {
        const bool ok=narrow(i<<16,dest);
        assert(ok==((i&0x7f80u)!=0x7f80u));
        if (ok) { assert(dest==i); ++converted; }
        assert(!narrow((i<<16)+1,dest));
    }
    assert(converted==65280);
    std::printf("PASS synthetic %zu finite patterns\n",converted);
}
struct Input { int shard; std::string name; size_t offset,bytes; };
int main(int argc,char **argv) {
    assert(argc==2 || argc==3);
    auto *out=ggml_init({size_t(8)<<20,nullptr,true});assert(out);
    self_test();
    if (argc==2) {assert(std::string(argv[1])=="check");ggml_free(out);return 0;}
    const fs::path root=argv[1],dest=argv[2];
    const auto type=GGML_TYPE_BF16;
    auto *h=gguf_init_empty();assert(h);
    gguf_set_val_u32(h,"strix.router.version",1);
    gguf_set_val_u32(h,"strix.router.type",uint32_t(type));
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
            if (name.rfind("blk.",0)!=0) continue;
            const auto leaf=name.substr(name.find('.',4)+1);
            if (leaf!="ffn_gate_inp.weight") continue;
            assert(t->type==GGML_TYPE_F32 && t->ne[0]==4096 && t->ne[1]==512);
            ++names[name];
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
    assert(names.size()==60 && inputs.size()==60 && read_size==503316480ULL);
    for (int i=0;i<60;++i) assert(names.at("blk."+std::to_string(i)+".ffn_gate_inp.weight")==1);
    std::vector<uint16_t> storage(read_size/4);
    std::vector<uint32_t> src(read_size/4/60);
    size_t count=0,bad=0;
    FILE *r=nullptr;
    int previous=-1;
    for (size_t j=0; j<inputs.size(); ++j) {
        const Input &item=inputs[j];
        if (previous!=item.shard) {
            if (r) assert(!fclose(r));
            r=fopen((root/files[item.shard]).c_str(),"rb");assert(r);previous=item.shard;
        }
        assert(item.bytes==src.size()*sizeof(uint32_t));
        assert(!fseeko(r,item.offset,SEEK_SET));
        assert(fread(src.data(),1,item.bytes,r)==item.bytes);
        posix_fadvise(fileno(r),item.offset,item.bytes,POSIX_FADV_DONTNEED);
        assert(2*count==gguf_get_tensor_offset(h,j));
        assert(gguf_get_tensor_size(h,j)==item.bytes/2);
        for (auto v:src) {
            assert(count<storage.size());
            if (!narrow(v,storage[count++])) ++bad;
        }
    }
    assert(!fclose(r) && count==storage.size());
    std::printf("CHECK %zu values, %zu not exact or not finite\n",count,bad);
    if (bad) { gguf_free(h);ggml_free(out);return 1; }
    assert(fs::space(dest.parent_path()).available>1024ULL*1024*1024);
    int fd=open(dest.c_str(),O_WRONLY|O_EXCL|O_CREAT|O_NOFOLLOW,0600);assert(fd>=0);
    FILE *w=fdopen(fd,"wb");assert(w && gguf_write_to_file_ptr(h,w,true));
    const size_t base=ftello(w);
    assert(base==gguf_get_meta_size(h));
    assert(fwrite(storage.data(),2,count,w)==count);
    const size_t length=ftello(w);
    assert(length==base+read_size/2);
    assert(!fflush(w));assert(!fsync(fd));assert(!fclose(w));
    gguf_free(h);ggml_free(out);
    std::printf("DONE BF16 %zu\n",length);
}
