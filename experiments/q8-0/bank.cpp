// Measure a bank of twelve independent Q8_0 dense projections per graph.
// All blocks use distinct buffers to avoid timing repeated reads from a tiny hot cache.
// Supply the same 847,872 reference floats saved with the scalar fixture.
#ifdef NDEBUG
#error "Verification requires assertions"
#endif
#include "ggml.h"
#include "ggml-backend.h"
#include "ggml-vulkan.h"
#include "ggml-impl.h"
#include <vector>
#include <cstdio>
#include <cassert>
#include <cstdint>
#include <cmath>
#include <cstring>

#include <algorithm>
#include <random>
#include <string>
#include <cstdlib>
#include <chrono>
int main(int argc,char**argv){
    assert(argc==3);
    const bool timed=std::string(argv[1])=="timing";
    assert(timed || std::string(argv[1])=="check");
    auto fp=fopen(argv[2],"rb");assert(fp);
    auto vk=ggml_backend_vk_init(0);assert(vk);
    std::mt19937 gen(7301);size_t count=0;
    const int shapes[][2]={{4096,6144},{4096,4096},{4096,1024},{4096,8192},{1024,4096}};
    for(auto & shape:shapes){
      const int k=shape[0],m=shape[1];
      ggml_init_params ip{size_t(32)<<20,nullptr,true};
      auto cw=ggml_init(ip);
      constexpr int R=12;
      ggml_tensor *weights[R];
      for(auto &wi:weights)wi=ggml_new_tensor_2d(cw,GGML_TYPE_Q8_0,k,m);
      auto w=weights[0];
      auto wm=ggml_backend_alloc_ctx_tensors(cw,vk);assert(wm);
      std::vector<uint8_t> data(ggml_nbytes(w));
      assert(data.size()==size_t(k)*m*34/32);
      for(size_t j=0;j<data.size();j+=34) {
        data[j]=uint8_t(gen());data[j+1]=0x0F+gen()%7;
        for(size_t q=2;q<34;++q)data[j+q]=1+gen()%255;
      }
      for(auto wi:weights)ggml_backend_tensor_set(wi,data.data(),0,data.size());
      for(int n:{1,2,3,4,5,6,7,8}){
        auto c=ggml_init(ip);
        auto b=ggml_new_tensor_2d(c,GGML_TYPE_F32,k,n);
        ggml_tensor *outs[R];
        auto g=ggml_new_graph(c);
        for(int block=0;block<R;++block){
            auto out=ggml_mul_mat(c,weights[block],b);
            ggml_build_forward_expand(g,out);
            outs[block]=out;
        }
        assert(ggml_graph_n_nodes(g)==R);
        auto mem=ggml_backend_alloc_ctx_tensors(c,vk);assert(mem);
        std::vector<float>x(k*n),z(m*n),ref(m*n);
        for(float &v:x)v=(int(gen()%2033)-1016)/2048.f;
        ggml_backend_tensor_set(b,x.data(),0,x.size()*4);
        std::vector<double> times;
        assert(fread(ref.data(),4,ref.size(),fp)==ref.size());
        for(int iter=0;iter<(timed && (n==3||n==4||n==7||n==2)?33:1);++iter){
          auto t=std::chrono::steady_clock::now();
          assert(ggml_backend_graph_compute(vk,g)==GGML_STATUS_SUCCESS);
          double us=std::chrono::duration<double,std::micro>(std::chrono::steady_clock::now()-t).count();
          if(iter>=8)times.push_back(us/R);
          if(iter>0 && iter!=32)continue;
          for(auto out:outs){
            ggml_backend_tensor_get(out,z.data(),0,z.size()*4);
            if(std::memcmp(z.data(),ref.data(),z.size()*4)){
              size_t d=0;while(d<z.size()&&!std::memcmp(&z[d],&ref[d],4))d++;
              fprintf(stderr,"DIFF170 %d %d %d %zu %g %g\n",k,m,n,d,z.at(d),ref.at(d));return 2;
            }
            count+=z.size();
          }
        }
        if(!times.empty()){
          std::sort(times.begin(),times.end());
          printf("TIM170 %d %d %d %.3f %.3f %.3f\n", k,m,n,times[3],times[12],times[21]);
        }
        ggml_backend_buffer_free(mem);ggml_free(c);
      }
      ggml_backend_buffer_free(wm);ggml_free(cw);
    }
    assert(fgetc(fp)==EOF);assert(!fclose(fp));ggml_backend_free(vk);printf("MATCH170 %zu\n",count);
}
