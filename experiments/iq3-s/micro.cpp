// A regression and timing fixture for the 397B IQ3_S expert projections.
// Run save once with the reference library, then check or timing with a candidate.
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
    assert(timed || std::string(argv[1])=="check" || std::string(argv[1])=="save");
    bool save=std::string(argv[1])=="save";
    auto fp=fopen(argv[2],save?"wbx":"rb");assert(fp);
    auto vk=ggml_backend_vk_init(0);assert(vk);
    std::mt19937 gen(7301);size_t count=0;
    for(int down=0;down<1;down++) {
      auto type=down?GGML_TYPE_IQ4_XS:GGML_TYPE_IQ3_S;
      const int k=down?512:4096,m=down?4096:512,E=512,N=10,nb=down?10:1;
      const auto bytes=ggml_type_size(type);
      assert(bytes==(down?136:110));
      ggml_init_params ip{size_t(32)<<20,nullptr,true};
      auto cw=ggml_init(ip);
      auto w=ggml_new_tensor_3d(cw,type,k,m,E);
      auto wm=ggml_backend_alloc_ctx_tensors(cw,vk);assert(wm);
      std::vector<uint8_t> data(ggml_nbytes(w)/E);
      for(int e=0;e<E;e++){
        for(size_t j=0;j<data.size();j+=4){uint32_t a=gen();std::memcpy(&data[j],&a,4);}
        for(size_t j=0;j<data.size();j+=bytes){data[j+1]=0x0e + e%6;}
        ggml_backend_tensor_set(w,data.data(),e*data.size(),data.size());
      }
      for(int n : {1,2,3,4,5,6,7,8})for(int kind=0;kind<(7);++kind) {
        auto c=ggml_init(ip);
        const int stride=kind?E:N;
        auto idsfull=ggml_new_tensor_2d(c,GGML_TYPE_I32,stride,n);
        auto ids=ggml_view_2d(c,idsfull,N,n,4*stride,0);
        auto b=ggml_new_tensor_3d(c,GGML_TYPE_F32,k,nb,n);
        auto f=ggml_new_tensor_3d(c,GGML_TYPE_F32,1,N,n);
        auto o=ggml_mul_mat_id(c,w,b,ids);
        auto out=down?ggml_mul(c,o,f):o;
        auto g=ggml_new_graph(c);ggml_build_forward_expand(g,out);
        auto mem=ggml_backend_alloc_ctx_tensors(c,vk);assert(mem);
        std::vector<float>x(k*nb*n),z(m*N*n),ref(m*N*n),sc(N*n);
        std::vector<int> ii(stride*n,-1);
        for(float &v:x)v=(int(gen()%2033)-1016)/2048.f;
        for(float &v:sc)v=(1+gen()%700)/801.f;
        for(int t=0;t<n;++t)for(int e=0;e<N;++e){
          int id=kind==2?(e==9?-1:(e+t)%10):kind==1?(t*91+e*27+51)%512:
            e<6?(e*27+51)%512:(t*91+e*27+103)%512;
          if(kind==3)id=(t%2)*37+(e*7+t/2)%12;
          if(kind==4)id=int((e*7 + t*t*5 + t*31)%22);
          if(kind==5)id=e==9&&t%2==0?0:e;
          if(kind==6)id=(e+3*t)%10;
          ii[stride*t+e]=id;
        }
        ggml_backend_tensor_set(b,x.data(),0,x.size()*4);
        ggml_backend_tensor_set(f,sc.data(),0,sc.size()*4);
        ggml_backend_tensor_set(idsfull,ii.data(),0,ii.size()*4);
        std::vector<double> times;
        if(!save)assert(fread(ref.data(),4,ref.size(),fp)==ref.size());
        for(int iter=0;iter<(timed && (n==3||n==4||n==7||n==2)?107:1);++iter){
          auto t=std::chrono::steady_clock::now();
          assert(ggml_backend_graph_compute(vk,g)==GGML_STATUS_SUCCESS);
          double us=std::chrono::duration<double,std::micro>(std::chrono::steady_clock::now()-t).count();
          if(iter>=7)times.push_back(us);
          ggml_backend_tensor_get(out,z.data(),0,z.size()*4);
          if(save){ assert(fwrite(z.data(),4,z.size(),fp)==z.size());
            ref=z;int nz=0;
            for(float a:ref){assert(std::isfinite(a));nz+=a!=0;}
            assert(nz>int(ref.size()*0.8));
          }else{
            if(std::memcmp(z.data(),ref.data(),z.size()*4)){
              size_t d=0;while(d<z.size()&&!std::memcmp(&z[d],&ref[d],4))d++;
              fprintf(stderr,"DIFF164 %d %d %d %zu %g %g\n",down,n,kind,d,z.at(d),ref.at(d));return 2;
            }
            count+=z.size();
          }
        }
        if(!times.empty()){
          std::sort(times.begin(),times.end());
          printf("TIM164 %d %d %.3f %.3f %.3f\n", n,kind,times[15],times[50],times[85]);
        }
        ggml_backend_buffer_free(mem);ggml_free(c);
      }
      ggml_backend_buffer_free(wm);ggml_free(cw);
    }
    if(!save)assert(fgetc(fp)==EOF);assert(!fclose(fp));ggml_backend_free(vk);printf("MATCH164 %zu\n",count);
}
