#ifdef NDEBUG
#error "Keep the model loader checks enabled"
#endif
#include "llama.h"
#include <cassert>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
int main(int argc,char **argv) {
    assert(argc==4);
    llama_model_params opt=llama_model_default_params();
    assert(ggml_backend_load(argv[3]));opt.load_mode=LLAMA_LOAD_MODE_NONE;opt.vocab_only=false;opt.no_alloc=true;opt.n_gpu_layers=0;
    const auto run=[&](bool success=true)->uint64_t{
        auto *m=llama_model_load_from_file(argv[success?2:1],opt);
        if (!success) {assert(!m);return 0;}
        assert(m && llama_model_n_layer(m)==60 && llama_model_n_embd(m)==6144);
        auto n=llama_model_size(m);
        llama_model_free(m);return n;
    };
    unsetenv("STRIX_M31_DENSE");unsetenv("STRIX_M31_SCOPE");
    run(false);
    const auto size=run();
    std::printf("SIZE %llu\n",(unsigned long long)size);
    assert(size==175442135040ULL);
    std::puts("BOTH_CHECKED");
}
