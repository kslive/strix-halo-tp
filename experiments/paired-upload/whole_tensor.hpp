// SPDX-License-Identifier: MIT
#pragma once
#include <algorithm>
#include <array>
#include <cerrno>
#include <chrono>
#include <condition_variable>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <limits>
#include <mutex>
#include <new>
#include <stdexcept>
#include <system_error>
#include <thread>
#include <unistd.h>
#include <vector>

namespace strix_stage {
// Keep the backend on the caller thread. Many multi-device tensors only
// support complete rows. Neither a disk block nor a page is a tensor row.
template<bool Check=false> class Reader {
    using tick = std::chrono::steady_clock;
    static constexpr size_t alignment=65536, max_bytes=size_t{1536}<<20;
    static constexpr size_t lanes=2, slice=size_t{16}<<20;
    struct Slot {
        size_t capacity=0;
        unsigned char *data=nullptr;
        bool filled=false,quit=false;
        int code=0;
        std::mutex guard;
        std::condition_variable state;
        std::thread worker;
        void allocate(){
            if(!capacity)return;
            void *p=nullptr;
            if(posix_memalign(&p,alignment,capacity)!=0)throw std::bad_alloc();
            data=static_cast<unsigned char *>(p);
        }
        ~Slot(){std::free(data);}
    };
    struct Job {
        int fd;
        const void *target;
        off_t offset;
        size_t skip,bytes,span;
    };
    std::array<Slot,lanes> storage;
    std::vector<Job> jobs;
    Slot verify;
    size_t cursor=0;
    bool started=false;
    uint64_t copied=0,waited=0;
    static int load(const Job& j,unsigned char *p,size_t off,size_t size){
        if(off>=j.skip+j.bytes || !size || size>j.span-off)return EINVAL;
        ssize_t got;
        do { got=::pread(j.fd,p,size,j.offset+static_cast<off_t>(off)); }
        while(got<0 && errno==EINTR);
        if(got<0)return errno?errno:EIO;
        // A final padded page may cross EOF, but every useful byte must exist.
        return size_t(got)<std::min(size,j.skip+j.bytes-off)?EIO:0;
    }
    void run(size_t k){
        auto& cell=storage[k];
        for(size_t i=k;i<jobs.size();i+=lanes){
            {
                std::unique_lock<std::mutex> hold(cell.guard);
                cell.state.wait(hold,[&]{return cell.quit || !cell.filled;});
                if(cell.quit)return;
            }
            const auto& job=jobs[i];
            const int error=load(job,cell.data,0,job.span);
            {
                std::lock_guard<std::mutex> hold(cell.guard);
                cell.code=error;
                cell.filled=true;
            }
            cell.state.notify_one();
            if(error)return;
        }
    }
    void check(const Job& j,const unsigned char *data){
        for(size_t off=0;off<j.span;off+=slice){
            size_t span=std::min(slice,j.span-off);
            int error=load(j,verify.data,off,span);
            if(error)throw std::system_error(error,std::generic_category(),"verification read");
            size_t start=off?0:j.skip,end=std::min(span,j.skip+j.bytes-off);
            if(start>end || std::memcmp(data+off+start,verify.data+start,end-start))
                throw std::runtime_error("tensor verification mismatch");
        }
    }
public:
    Reader()=default;
    Reader(const Reader&)=delete;
    Reader& operator=(const Reader&)=delete;
    ~Reader(){
        // The progress callback or a failed upload can stop a load early.
        for(auto& c:storage){
            {
                std::lock_guard<std::mutex> hold(c.guard);
                c.quit=true;
            }
            c.state.notify_one();
        }
        for(auto& c:storage)if(c.worker.joinable())c.worker.join();
    }
    bool add(int fd,const void *target,size_t pos,size_t bytes,size_t align){
        if(started || fd<0 || !target || !align || align>alignment || (align&(align-1)) ||
           !bytes || bytes>max_bytes)return false;
        const auto skip=pos%align,span=(skip+bytes+align-1)&~(align-1);
        if(span>max_bytes || pos-skip>size_t(std::numeric_limits<off_t>::max())-span)return false;
        auto& cell=storage[jobs.size()%lanes];
        cell.capacity=std::max(cell.capacity,span);
        jobs.push_back({fd,target,static_cast<off_t>(pos-skip),skip,bytes,span});
        return true;
    }
    void start(){
        if(started)throw std::logic_error("duplicate tensor queue start");
        started=true;
        for(auto& c:storage)c.allocate();
        if(Check && !jobs.empty()){verify.capacity=slice;verify.allocate();}
        for(size_t i=0;i<std::min(lanes,jobs.size());++i)
            storage[i].worker=std::thread([this,i]{run(i);});
    }
    template<class Send> void upload(const void *target,size_t bytes,Send send){
        if(!started || cursor>=jobs.size() || target!=jobs[cursor].target ||
           bytes!=jobs[cursor].bytes)throw std::logic_error("tensor queue order changed");
        const auto& job=jobs[cursor];
        auto& cell=storage[cursor%lanes];
        auto t=tick::now();
        {
            std::unique_lock<std::mutex> hold(cell.guard);
            cell.state.wait(hold,[&]{return cell.filled;});
            if(cell.code)throw std::system_error(cell.code,std::generic_category(),"tensor pread");
        }
        waited+=uint64_t(std::chrono::duration_cast<std::chrono::nanoseconds>(tick::now()-t).count());
        if(Check)check(job,cell.data);
        send(static_cast<const unsigned char *>(cell.data)+job.skip,size_t(0),bytes);
        copied+=bytes;
        ++cursor;
        {
            std::lock_guard<std::mutex> hold(cell.guard);
            cell.filled=false;
        }
        cell.state.notify_one();
    }
    bool complete()const{return started && cursor==jobs.size();}
    size_t count()const{return cursor;}
    uint64_t bytes()const{return copied;}
    uint64_t checked()const{return Check?copied:0;}
    uint64_t wait_ns()const{return waited;}
    size_t reserved()const{return storage[0].capacity+storage[1].capacity+verify.capacity;}
};
} // namespace strix_stage
