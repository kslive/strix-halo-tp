#include "ms_lag_link.hpp"
#include "src/runtime/distributed/rdma_communicator.hpp"
#include "src/runtime/distributed/tp_all_reduce.hpp"
#include <arpa/inet.h>
#include <sys/socket.h>
#include <unistd.h>
#include <cerrno>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <stdexcept>
#include <string>
#include <vector>

namespace {
namespace d=gufo::distributed;
bool transfer(int fd, bool write, const void* ptr, size_t count) {
  while (count) {
    auto n=write?::send(fd,ptr,count,MSG_NOSIGNAL) : ::recv(fd,const_cast<void*>(ptr),count,0);
    if (n<0 && errno==EINTR) continue;
    if(n<=0) return false;
    ptr=static_cast<const std::uint8_t*>(ptr)+n;
    count-=std::size_t(n);
  }
  return true;
}
class Bootstrap final:public d::TpBootstrap {
  int fd_;
 public:
  explicit Bootstrap(int fd):fd_(fd) {
    ::sockaddr_storage s{};
    socklen_t sl=sizeof(s);
    // The parent process owns the authenticated network stream. Children
    // receive only their own end of a new private UNIX socketpair.
    if(fd<3 || getpeername(fd,reinterpret_cast<sockaddr*>(&s),&sl) ||
       s.ss_family!=AF_UNIX) throw std::runtime_error("invalid bootstrap fd");
    timeval t{120,0};
    if(setsockopt(fd,SOL_SOCKET,SO_RCVTIMEO,&t,sizeof(t)) ||
       setsockopt(fd,SOL_SOCKET,SO_SNDTIMEO,&t,sizeof(t)))
      throw std::runtime_error("failed to set bootstrap timeout");
  }
  bool Exchange(std::span<const std::uint8_t> in,std::vector<std::uint8_t>* out,
                std::string* err) override {
    auto sz=htonl(static_cast<std::uint32_t>(in.size()));
    std::uint32_t n=0;
    if(in.size()<=65536 && transfer(fd_,true,&sz,sizeof(sz)) &&
       transfer(fd_,true,in.data(),in.size()) && transfer(fd_,false,&n,sizeof(n)) &&
       ntohl(n)<=65536) {
      out->resize(ntohl(n));
      if(transfer(fd_,false,out->data(),out->size()))return true;
    }
    if(err)*err="paired bootstrap frame failed";
    return false;
  }
  gufo::net::Socket watch() const noexcept override {return fd_;}
};
struct Pair {
  std::shared_ptr<d::TpCommunicator> c;
  d::TpAllReduce ops;
  d::StartedGather pending;
  bool active=false;
  bool in_op=false;
  std::uint64_t exchanges=0,bytes=0;
};
bool ok(bool result, const std::string& err){
  if(!result)std::fprintf(stderr,"MS_LAG_FAILURE %.240s\n",err.c_str());
  return result;
}
}

void* ms_lag_open(int fd, std::uint32_t rank, const char* dev) noexcept try {
  if(rank>1||!dev||std::strlen(dev)>48||!dev[0])return nullptr;
  Bootstrap boot(fd);
  auto p=std::make_unique<Pair>();
  d::RdmaCommunicatorConfig cfg;
  cfg.rank=rank;cfg.hip_device=0;cfg.rdma_device=dev;
  cfg.rdma_port=1;cfg.gid_index=1;
  cfg.window_bytes=24U<<20;
  cfg.exchange_timeout=std::chrono::seconds(70);
  std::string err;
  p->c=d::CreateRdmaCommunicator(cfg,boot,&err);
  if(!ok(bool(p->c),err)) return nullptr;
  p->ops=d::MakeTpAllReduce(p->c);
  std::fprintf(stderr,"MS_LAG_CONNECTED %u %.255s\n",rank,p->c->Describe().c_str());
  return p.release();
} catch(const std::exception& e){std::fprintf(stderr,"MS_LAG_OPEN %.192s\n",e.what());return nullptr;}
catch(...){return nullptr;}
void ms_lag_close(void* ctx) noexcept {
  auto* p=static_cast<Pair*>(ctx);
  if(p){
    std::fprintf(stderr,"MS_LAG_DONE %llu %llu\n",
                 (unsigned long long)p->exchanges,(unsigned long long)p->bytes);
    delete p;
  }
}
void ms_lag_abort(void* ctx) noexcept try {
  if(ctx)static_cast<Pair*>(ctx)->c->Abort("pair operation failed");
} catch(...) {}
bool ms_lag_begin(void* ctx, std::uint64_t scope) noexcept try {
  auto* p=static_cast<Pair*>(ctx); std::string err;
  if(!p||p->active||p->in_op||!scope||!ok(p->c->BeginOperation(scope,&err),err))return false;
  p->in_op=true;return true;
} catch(...) {return false;}
bool ms_lag_end(void* ctx, std::uint64_t scope) noexcept try {
  auto* p=static_cast<Pair*>(ctx); std::string err;
  if(!p||p->active||!p->in_op||!ok(p->c->CheckQueued(&err),err)||
     !ok(p->c->EndOperation(scope,&err),err))return false;
  p->in_op=false;return true;
} catch(...) {return false;}
bool ms_lag_gather(void* ctx, const void* src, void* dst, std::size_t rows,
                   std::size_t cols, void* stream, bool later) noexcept try {
  auto* p=static_cast<Pair*>(ctx);std::string err;
  if(!p||!p->in_op||p->active||!src||!dst||src==dst||!rows||!cols||
     cols>1048576||rows>65536||rows*cols*4>p->c->MaxPartialBytes())return false;
  auto s=static_cast<hipStream_t>(stream);
  const d::GatherBlock block{0,dst,rows,cols,cols,sizeof(float)};
  if(later) {
    if(!ok(d::StartGather(*p->c,src,block,s,&p->pending,&err),err))return false;
    p->active=true;
  } else {
    if(!ok(d::QueueGather(*p->c,src,{&block,1},s,&err),err))return false;
  }
  ++p->exchanges;p->bytes+=rows*cols*4;
  return true;
} catch(...) {return false;}
bool ms_lag_finish(void* ctx, void* stream) noexcept try {
  auto* p=static_cast<Pair*>(ctx);if(!p||!p->active||!p->in_op)return false;
  d::FinishGather(p->pending,static_cast<hipStream_t>(stream));
  p->active=false;return true;
} catch(...) {return false;}
bool ms_lag_sum(void* ctx, float* dst, std::size_t n, void* stream) noexcept try {
  auto* p=static_cast<Pair*>(ctx);std::string err;
  if(!p||!dst||!n||p->active||!p->in_op||n>p->c->MaxPartialBytes()/sizeof(float))return false;
  if(!ok(p->ops.reduce(dst,n*sizeof(float),static_cast<hipStream_t>(stream),&err),err))return false;
  ++p->exchanges;p->bytes+=n*sizeof(float);
  return true;
} catch(...){return false;}
