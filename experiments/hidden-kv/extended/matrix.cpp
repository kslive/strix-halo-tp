// SPDX-License-Identifier: MIT
#include "samples.hpp"
#include "ggml.h"
#include "ggml-alloc.h"
#include "ggml-backend.h"
#if !defined(CPU_REFERENCE)
#include "ggml-vulkan.h"
#endif
using namespace sample;
static void run(ggml_backend_t backend,form shape,unsigned salt,FILE *proof){
    const fixture f(shape,salt);
    ggml_context *ctx=ggml_init({8388608,nullptr,true});
    VALID(ctx && ggml_row_size(GGML_TYPE_Q8_0,hk)==step);
    auto src=ggml_new_tensor_3d(ctx,GGML_TYPE_F32,hk,heads,f.n);
    auto q=ggml_permute(ctx,src,0,2,1,3);
    auto k=ggml_new_tensor_4d(ctx,GGML_TYPE_Q8_0,hk,f.capacity,1,1);
    auto v=ggml_view_4d(ctx,k,hv,f.capacity,1,1,k->nb[1],k->nb[2],k->nb[3],0);
    auto mask=ggml_new_tensor_2d(ctx,GGML_TYPE_F16,f.capacity,f.n);
    auto out=ggml_flash_attn_ext(ctx,q,k,v,mask,0.0625f,0.0f,0.0f);
    VALID(ggml_prec_set_acc(out,GGML_PREC_F32));
    for(auto leaf:{src,k,mask})ggml_set_input(leaf);
    ggml_set_output(out);
    auto graph=ggml_new_graph(ctx);
    ggml_build_forward_expand(graph,out);
    VALID(ggml_backend_supports_op(backend,out));
    auto mem=ggml_backend_alloc_ctx_tensors(ctx,backend);
    VALID(mem && ggml_nbytes(k)==f.kv.size() && k->data==v->data);
    VALID(ggml_nbytes(src)==f.q.size()*sizeof(float) && ggml_nbytes(mask)==f.mask.size()*2);
    VALID(ggml_nbytes(out)==sizeof(float)*heads*hv*f.n);
    ggml_backend_tensor_set(src,f.q.data(),0,ggml_nbytes(src));
    ggml_backend_tensor_set(mask,f.mask.data(),0,ggml_nbytes(mask));
    std::vector<float> actual(ggml_nelements(out)),gold;
    for(unsigned version:{0,1,2,3,4,5,6,0}){
        auto kv=f.variant(version);
        ggml_backend_tensor_set(k,kv.data(),0,kv.size());
        VALID(ggml_backend_graph_compute(backend,graph)==GGML_STATUS_SUCCESS);
        ggml_backend_synchronize(backend);
        ggml_backend_tensor_get(out,actual.data(),0,ggml_nbytes(out));
        if(gold.empty()){
            gold=actual;
            VALID(std::fwrite(actual.data(),sizeof(float),actual.size(),proof)==actual.size());
            continue;
        }
        auto d=compare(f.n,gold,actual);
        std::printf("row %zu %zu %zu %u %u %zu %zu %zu %zu %.9g\n",
            f.n,f.active,f.capacity,salt,version,d.bits,d.changed,d.front,d.last,double(d.worst));
        if(!version || (f.active==f.capacity && version<6))VALID(d.bits==0);
        if(version==6)VALID(d.changed>0 && d.worst>0);
#if defined(CPU_REFERENCE)
        if(version<6)VALID(d.changed==0);
#endif
    }
    ggml_backend_buffer_free(mem);
    ggml_free(ctx);
}
int main(int argc,char **argv){
    VALID(argc==3);
    const bool quick=std::strcmp(argv[1],"quick")==0;
    VALID(quick || !std::strcmp(argv[1],"active")|| !std::strcmp(argv[1],"scalar")|| !std::strcmp(argv[1],"legacy"));
#if defined(CPU_REFERENCE)
    auto reg=ggml_backend_load("libggml-cpu.so");
    VALID(reg);
    auto backend=ggml_backend_dev_init(ggml_backend_reg_dev_get(reg,0),nullptr);
#else
    auto backend=ggml_backend_vk_init(0);
#endif
    VALID(backend);
    FILE *f=std::fopen(argv[2],"wbx");
    VALID(f);
    unsigned n=0;
    for(unsigned salt=0;salt<(quick?1u:4u);++salt){
        for(auto shape:shapes){
            if(quick && shape.n!=45 && !(shape.n==4 && shape.active==175))continue;
            run(backend,shape,salt,f);
            ++n;
        }
    }
    VALID(n==(quick?2:128) && std::fclose(f)==0);
    ggml_backend_free(backend);
    std::printf("done %u\n",n);
}
