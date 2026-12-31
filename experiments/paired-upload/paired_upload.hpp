// SPDX-License-Identifier: MIT
#pragma once
#include <algorithm>
#include <array>
#include <cstddef>
#include <cstring>
#include <exception>
#include <limits>
#include <system_error>
#include <thread>
#include <vector>

// The caller owns a complete read-only tensor until both uploads return.
// Discover all destination metadata on the caller thread. RPC endpoints
// then consume disjoint spans of each input row via their own queues.
namespace strix_upload {
struct Span {
    size_t start, width, count, stride;
    size_t bytes() const { return width*count; }
};
struct Split {
    std::array<Span,2> rank{};
    bool assign(size_t total,size_t stride,size_t a,size_t b,size_t out0,size_t out1){
        if(!total || !stride || total%stride || a==0 || b==0 || a>=stride || b!=stride-a)
            return false;
        const size_t count=total/stride;
        if(out0!=a*count || out1!=b*count)return false;
        rank[0]={0,a,count,stride};
        rank[1]={a,b,count,stride};
        return true;
    }
    template<class Send> void run(Send send) const {
        std::exception_ptr secondary;
        std::thread worker;
        try {
            worker=std::thread([&]{
                try { send(1,rank[1]); }
                catch(...) { secondary=std::current_exception(); }
            });
        } catch(const std::system_error&){
            send(0,rank[0]);send(1,rank[1]);
            return;
        }
        try { send(0,rank[0]); }
        catch(...) { worker.join(); throw; }
        worker.join();
        if(secondary)std::rethrow_exception(secondary);
    }

    // Test build only. Compare every byte, including the final partial
    // slice and any row that crosses one or several readback boundaries.
    template<class Get> bool check(const void *src,Get get,size_t limit=16u<<20) const {
        if(!src || !limit)return false;
        const auto *raw=static_cast<const unsigned char *>(src);
        std::vector<unsigned char> chunk(std::min(limit,std::max(rank[0].bytes(),rank[1].bytes())));
        for(unsigned id=0;id<2;++id){
            auto s=rank[id];
            if(!s.width || !s.count || chunk.empty())return false;
            for(size_t begin=0;begin<s.bytes();){
                const size_t n=std::min(chunk.size(),s.bytes()-begin);
                get(id,chunk.data(),begin,n);
                size_t used=0;
                while(used<n){
                    const size_t pos=begin+used, col=pos%s.width;
                    const size_t bytes=std::min(n-used,s.width-col);
                    const size_t at=(pos/s.width)*s.stride+s.start+col;
                    if(std::memcmp(raw+at,chunk.data()+used,bytes))return false;
                    used+=bytes;
                }
                begin+=n;
            }
        }
        return true;
    }
};
}  // namespace strix_upload
