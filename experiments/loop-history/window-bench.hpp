// SPDX-License-Identifier: MIT
// Measures only the join, scratch restoration and one dependent read.
// The rest of attention and the model are excluded from this measurement.
#pragma once
#include "window-view.hpp"
#include "ggml-alloc.h"
#include <algorithm>
#include <array>
#include <chrono>
#include <cstdio>
#include <memory>
#include <vector>

namespace strix_window::bench {
using Bytes=std::vector<std::uint8_t>;
inline void ensure(bool b) { GGML_ASSERT(b); }
inline void put(ggml_tensor * t,std::size_t offset,const Bytes & data) {
    ensure(offset+data.size()<=ggml_nbytes(t));
    ggml_backend_tensor_set(t,data.data(),offset,data.size());
}
inline void match(ggml_tensor * t,std::size_t offset,const Bytes & truth) {
    ensure(offset+truth.size()<=ggml_nbytes(t));
    Bytes data(truth.size());
    ggml_backend_tensor_get(t,data.data(),offset,data.size());
    ensure(data==truth);
}
inline void measure(ggml_backend_t gpu,ggml_type type,int n,int w,int copies) {
    ensure(gpu && copies>0 && copies<=28 && n>0 && w>0 && n+w<=1048576);
    std::unique_ptr<ggml_context,decltype(&ggml_free)> ctx(ggml_init({8u<<20,nullptr,true}),ggml_free);
    auto * c=ctx.get();
    auto * cache=ggml_new_tensor_3d(c,type,576,n+w,1);
    auto * swa=ggml_new_tensor_3d(c,type,576,w,1);
    const auto stride=ggml_row_size(type,576);
    auto * prefix=ggml_view_4d(c,cache,576,1,n,1,stride,stride,n*stride,0);
    auto * window=ggml_view_4d(c,swa,576,1,w,1,stride,stride,w*stride,0);
    std::array<ggml_cgraph *,2> graphs{};
    std::array<std::vector<ggml_tensor *>,2> samples;
    for(int algorithm:{0,1}) {
        auto * graph=graphs[algorithm]=ggml_new_graph(c);
        for(int i=0;i<copies;++i) {
            Scratch scratch;
            auto * k=algorithm?append(c,graph,prefix,window,scratch):ggml_concat(c,prefix,window,2);
            ensure(k && ggml_nbytes(k)==(n+w)*stride);
            // Capture rows straddling the old/new boundary before restoring.
            auto * border=ggml_view_4d(c,k,576,1,2,1,stride,stride,2*stride,(n-1)*stride);
            auto * read=ggml_dup(c,border);
            samples[algorithm].push_back(read);
            ggml_build_forward_expand(graph,read);
            scratch.finish(c,graph,read);
        }
    }
    std::unique_ptr<ggml_backend_buffer,decltype(&ggml_backend_buffer_free)> buffer(
        ggml_backend_alloc_ctx_tensors(c,gpu),ggml_backend_buffer_free);
    ensure(buffer.get()!=nullptr);
    ggml_backend_buffer_clear(buffer.get(),0);
    Bytes edge(stride),fresh(stride),pad(stride),expect(2*stride);
    Bytes back(stride);
    auto pattern=[&](unsigned tick) {
        for(std::size_t j=0;j<stride;++j) {
            edge[j]=std::uint8_t(107*j+tick);
            fresh[j]=std::uint8_t(19*j+7*tick+3);
            pad[j]=std::uint8_t(31*j+tick*5+5);
            expect[j]=edge[j];
            expect[j+stride]=fresh[j];
        }
        put(cache,(n-1)*stride,edge);
        put(cache,n*stride,pad);
        put(cache,(n+w-1)*stride,pad);
        put(swa,0,fresh);
        back=fresh;
        put(swa,(w-1)*stride,back);
    };
    unsigned round=0;
    auto compute=[&](int a) {
        // RPC graph submission only drains the local send queue. A blocking
        // read of one dependent byte waits for the remote device as well.
        std::uint8_t observed=0;
        const auto current=static_cast<std::uint8_t>(++round*13+1);
        fresh.front()=current;
        expect[stride]=current;
        ggml_backend_tensor_set(swa,&current,0,1);
        const auto start=std::chrono::steady_clock::now();
        ensure(ggml_backend_graph_compute(gpu,graphs[a])==GGML_STATUS_SUCCESS);
        ggml_backend_tensor_get(samples[a].back(),&observed,stride,1);
        const auto end=std::chrono::steady_clock::now();
        ensure(observed==current);
        return std::chrono::duration<double,std::micro>(end-start).count()/copies;
    };
    auto check=[&](int a) {
        for(auto * p:samples[a]) match(p,0,expect);
        match(cache,(n-1)*stride,edge);
        match(cache,n*stride,pad);
        match(cache,(n+w-1)*stride,pad);
        match(swa,0,fresh);
        match(swa,(w-1)*stride,back);
    };
    for(int a:{0,1,1,0}) { pattern(1+a);compute(a);check(a); }
    std::array<std::array<double,12>,2> times{};
    for(int r=0;r<12;++r) {
        for(int x:{0,1}) {
            const int a=x^(r&1);
            times[a][r]=compute(a);
        }
    }
    for(int a:{1,0}) { pattern(91+a);compute(a);check(a); }
    std::fprintf(stderr,"tail-bench %s %s %d %d %d",ggml_backend_name(gpu),ggml_type_name(type),n,w,copies);
    for(const auto & series:times)for(auto v:series)std::fprintf(stderr," %.4f",v);
    std::fprintf(stderr,"\n");
    std::fflush(stderr);
}
inline void run(ggml_backend_dev_t dev,bool short_test) {
    std::unique_ptr<ggml_backend,decltype(&ggml_backend_free)> owner(ggml_backend_dev_init(dev,nullptr),ggml_backend_free);
    ensure(owner.get()!=nullptr);
    for(auto type:{GGML_TYPE_Q8_0,GGML_TYPE_F16,GGML_TYPE_Q4_0}){
        for(int n:{256,512,768,1024,2048,4096,8192,16384,32768,65536,131072,262144}) {
            if(short_test && n>8192)break;
            measure(owner.get(),type,n,256,n>=131072?2:n>=32768?4:8);
        }
    }
}
} // namespace strix_window::bench
