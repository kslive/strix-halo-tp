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
    assert(argc==6);
    llama_model_params opt=llama_model_default_params();
    assert(ggml_backend_load(argv[5]));opt.load_mode=LLAMA_LOAD_MODE_NONE;opt.vocab_only=false;opt.no_alloc=true;opt.n_gpu_layers=0;
    const auto run=[&](bool success=true)->uint64_t{
        auto *m=llama_model_load_from_file(argv[1],opt);
        if (!success) {assert(!m);return 0;}
        assert(m && llama_model_n_layer(m)==60 && llama_model_n_embd(m)==4096);
        auto n=llama_model_size(m);
        llama_model_free(m);return n;
    };
    unsetenv("STRIX_Q397_DENSE");unsetenv("STRIX_Q397_SCOPE");
    unsetenv("STRIX_Q397_ROUTER");
    const auto orig=run();
    setenv("STRIX_Q397_ROUTER", argv[1],1);run(false);
    setenv("STRIX_Q397_ROUTER", argv[2],1);run(false);
    setenv("STRIX_Q397_ROUTER", argv[4],1);
    auto base=run();
    std::printf("BASE %llu %llu\n",(unsigned long long)orig,(unsigned long long)base);
    assert(orig-base==251658240ULL);
    for (int i=2;i<=3;++i) {
        setenv("STRIX_Q397_DENSE",argv[i],1);
        for (const char *scope:{"all","mixed","mixer"}) {
            setenv("STRIX_Q397_SCOPE",scope,1);
            const auto v=run();
            size_t bytes=!std::strcmp(scope,"all")?8088453120ULL:(!std::strcmp(scope,"mixed")?4335ULL:3060ULL)*1024*1024;
            std::printf("SIZE %d %s %llu %llu\n",i+2,scope,(unsigned long long)v,(unsigned long long)(base-v));
            std::fflush(stdout);
            assert(base-v==bytes/34*(i==2?16:12));
        }
    }
    setenv("STRIX_Q397_SCOPE","bad",1);run(false);
    setenv("STRIX_Q397_SCOPE","all",1);setenv("STRIX_Q397_DENSE",argv[1],1);run(false);
    unsetenv("STRIX_Q397_DENSE");unsetenv("STRIX_Q397_SCOPE");assert(run()==base);
    unsetenv("STRIX_Q397_ROUTER");assert(run()==orig);
    std::puts("ALL_OK");
}
