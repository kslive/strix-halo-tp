// SPDX-License-Identifier: MIT
#include "window-view.hpp"
#include "ggml-cpu.h"
#include <vector>
#include <memory>
#include <stdexcept>
#include <iostream>

namespace {
void require(bool ok){if(!ok)throw std::runtime_error("incorrect window view");}
using Byte=std::uint8_t;
using Buffer=std::vector<Byte>;
std::uint64_t total=0;
unsigned cases=0,negative=0,executed=0;
void run(ggml_type type,int n,int w,int extra) {
    std::unique_ptr<ggml_context,decltype(&ggml_free)> ctx(ggml_init({72u<<20,nullptr,false}),ggml_free);
    auto * c=ctx.get();
    auto * backing=ggml_new_tensor_3d(c,type,576,n+extra,1);
    auto * small=ggml_new_tensor_3d(c,type,576,w+256,1);
    const auto stride=ggml_row_size(type,576);
    auto view=[&](ggml_tensor * t,std::int64_t rows,std::size_t offset=0){
        return ggml_view_4d(c,t,576,1,rows,1,stride,stride,t->nb[2],offset);
    };
    auto * prefix=view(backing,n);
    auto * window=view(small,w);
    const auto guarded=[&](ggml_tensor * a,ggml_tensor * b){
        require(!strix_window::eligible(a,b));
        ++negative;
    };
    guarded(prefix,prefix);
    {
        auto wrong=*small;
        wrong.data=backing->data;
        auto shadow=*window;
        shadow.view_src=&wrong;
        shadow.data=wrong.data;
        guarded(prefix,&shadow);
    }
    guarded(nullptr,window);
    guarded(prefix,nullptr);
    guarded(prefix,view(small,w,stride));
    guarded(prefix,view(small,w-1));
    guarded(backing,window);
    guarded(window,small);
    for(auto * t:{window,prefix}){
        auto bad=*t;
        bad.nb[2]+=stride;
        guarded(&bad,window);
        bad=*t;
        bad.ne[3]=2;
        guarded(prefix,&bad);
        bad=*t;
        bad.ne[2]=1;
        guarded(prefix,&bad);
    }
    auto * graph=ggml_new_graph(c);
    strix_window::Scratch scratch;
    auto * result=strix_window::append(c,graph,prefix,window,scratch);
    ++cases;
    if(extra<w || w>1024){require(!result && ggml_graph_n_nodes(graph)==0);return;}
    require(result && result->view_src==backing && result->view_offs==0);
    require(ggml_is_contiguous(result) && result->ne[2]==n+w);
    require(ggml_nbytes(result)==stride*std::size_t(n+w));
    auto * consumed=ggml_dup(c,result);
    require(scratch.saved && scratch.tail && !strix_window::append(c,graph,prefix,window,scratch));
    scratch.finish(c,graph,consumed);
    require(!scratch.saved && !scratch.tail);
    Buffer source(ggml_nbytes(small)),truth(ggml_nbytes(backing));
    for(std::size_t i=0;i<truth.size();++i)truth[i]=Byte(i*3+17);
    std::memcpy(backing->data,truth.data(),truth.size());
    for(unsigned cycle=0;cycle<4;++cycle){
        for(std::size_t i=0;i<source.size();++i)source[i]=Byte(i*13+1+cycle*37);
        std::memcpy(small->data,source.data(),source.size());
        // Change the old padding each time to distinguish restoration from zero-fill.
        for(std::size_t z=stride*n;z<truth.size();++z)truth[z]=Byte(z*11+23+cycle*17);
        std::memcpy(backing->data,truth.data(),truth.size());
        require(ggml_graph_compute_with_ctx(c,graph,2)==GGML_STATUS_SUCCESS);
        require(!std::memcmp(consumed->data,truth.data(),stride*n));
        require(!std::memcmp(static_cast<Byte*>(consumed->data)+stride*n,source.data(),stride*w));
        require(!std::memcmp(backing->data,truth.data(),truth.size()));
        require(!std::memcmp(small->data,source.data(),source.size()));
        total+=truth.size()+source.size();
        ++executed;
    }
}
}
int main(){
    try{
        for(auto type:{GGML_TYPE_F16,GGML_TYPE_Q4_0,GGML_TYPE_Q8_0})
         for(int n:{256,512,2048,8192,16384})
          for(int w:{256,512,768,1024,1280})
           for(int gap:{0,w-1,w,w+256}) run(type,n,w,gap);
        require(cases==300 && negative==4200 && executed==480);
        std::cout<<"layouts "<<cases<<" negative "<<negative<<" executions "<<executed<<" bytes "<<total<<"\n";
    }catch(const std::exception& e){std::cerr<<e.what()<<"\n";return 1;}
}
