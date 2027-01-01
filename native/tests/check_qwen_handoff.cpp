// SPDX-License-Identifier: MIT
#ifdef NDEBUG
#undef NDEBUG
#endif
#include "../../experiments/paired-rows/paired_reads.hpp"
#include <cassert>
#include <cstdio>
#include <functional>
#include <string>
#include <vector>

using namespace strix_qrows;
namespace {
using Bytes = std::vector<char>;
struct Disk {
  struct ColumnRange { size_t src_offset, bytes; };
  using R = std::span<const ColumnRange>;
  const Bytes& source;
  std::vector<std::function<void()>> work{};
  size_t done = 0;
  bool fail_read=false,fail_wait=false;
  bool CopyColumns(unsigned f, uint64_t off, size_t count, size_t stride,
                   R cols, char* a, std::string*, R peer={}, char* b=nullptr) {
    if (fail_read) return false;
    assert(f==2 && count && cols.size()==1 && peer.size()==!!b);
    assert(off+count*stride<=source.size());
    auto add=[&](ColumnRange c, char* out) {
      assert(c.bytes && c.src_offset+c.bytes<=stride && out);
      work.emplace_back([=,this]{
        for(size_t row=0; row<count; ++row)
          std::memcpy(out+row*c.bytes,source.data()+off+row*stride+c.src_offset,c.bytes);
      });
    };
    add(cols[0],a);
    if(b) add(peer[0],b);
    return true;
  }
  size_t Position() const { return work.size(); }
  bool Wait(size_t p,std::string*) {
    if(fail_wait) return false;
    assert(p<=work.size());
    while(done<p) work[done++]();
    return true;
  }
};
constexpr size_t Capacity=89;
constexpr size_t Depth=3;
using Packets=std::vector<Bytes>;
struct Channel {
  unsigned rank;
  Packets& trace;
  Bytes tx=Bytes(Capacity*Depth,1), check=Bytes(Capacity*Depth,2);
  char* send=rank ? nullptr : tx.data();
  char* reference=check.data();
  size_t count=0,bytes=0;
  bool fail_wire=false,fail_header=false,flipped=false;
  bool agree(const void* ptr,size_t n,std::string*) {
    if(fail_header) return false;
    const auto* p=static_cast<const char*>(ptr);
    if(!rank) {trace.emplace_back(p,p+n);return true;}
    assert(count<trace.size());
    return trace[count++]==Bytes(p,p+n);
  }
  bool transfer(char* gpu,size_t n,std::string*) {
    if(fail_wire) return false;
    assert(n && n<=Capacity);
    if(!rank) trace.emplace_back(gpu,gpu+n);
    else {
      assert(count<trace.size() && trace[count].size()==n);
      std::memcpy(gpu,trace[count++].data(),n);
      if(flipped) gpu[n-1]^=1;
    }
    return true;
  }
  bool compare(char* x,char* y,size_t n,std::string*) {
    bytes+=n;
    return !std::memcmp(x,y,n);
  }
};
uint64_t cases=0,checked=0,shapes=0;
template<unsigned N,bool Audit>
void verify(unsigned w, unsigned rows) {
  Packets trace;
  const Layout d{2,17,rows,2*w,w};
  Bytes whole(d.offset+d.rows*d.stride);
  for(size_t i=0;i<whole.size();++i)whole[i]=char(i*31+(i>>7)+(i>>15));
  for(unsigned rank=0;rank<2;++rank) {
    Channel net{rank,trace};
    Disk disk{whole};
    Pipeline<Disk,Channel,Capacity,Depth,N,Audit> load;
    const size_t span=rows*w, n=3;
    Bytes dst(n*span+2,0);
    for(size_t k=0;k<n;++k)
      assert(load.pack(disk,net,d,rank*w,whole.size(),dst.data()+1+k*span,nullptr));
    assert(load.finish(disk,net,nullptr));
    assert(!load.finish(disk,net,nullptr));
    assert(!load.pack(disk,net,d,rank*w,whole.size(),dst.data(),nullptr));
    assert(disk.Wait(disk.Position(),nullptr));
    assert(!rank || net.count==trace.size());
    assert(load.tensors==n && load.total==span*n);
    assert(load.forwarded==n*(rows*N/8)*w);
    assert(net.bytes==(Audit ? load.forwarded : 0));
    assert(dst.front()==0 && dst.back()==0);
    for(size_t row=0;row<rows*n;++row)
      assert(!std::memcmp(dst.data()+1+row*w,whole.data()+d.offset+(row%rows)*d.stride+rank*w,w));
    ++cases;
    checked+=n*span;
  }
}
template<unsigned N> void many() {
  for(unsigned w=1;w<=Capacity;++w)
    for(unsigned r : {1,2,7,8,31,76,250,384}) {
      verify<N,true>(w,r);
      verify<N,false>(w,r);
    }
  for(size_t w : {1u,4095u,131072u,2031616u,2072576u,2097152u,2564096u,3276800u,33554432u})
    for(size_t rows=1;rows<=512;++rows) {
      size_t seen=0,total=0;
      bool ok=groups<kSlotBytes,N>(rows,w,
          [&](size_t row,size_t count,size_t prefix) {
            assert(row==seen && count && prefix<=count && prefix*w<=kSlotBytes);
            seen+=count;
            total+=prefix;
            return true;
          });
      assert(ok && seen==rows && total==(rows*N)/8);
      ++shapes;
    }
  if constexpr(N>1) many<N-1>();
}
void failures() {
  Header header{};
  assert(!header.fill("",3,true) && !header.fill(std::string(64,'x'),3,true));
  assert(!header.fill(std::string(64,'f'),8,true));
  assert(header.fill(std::string(64,'0'),3,true));
  using Test=Pipeline<Disk,Channel,Capacity,Depth,3,true>;
  Layout d{2,1,160,40,20};
  assert(!d.valid(2,0,9999,Capacity));
  assert(!d.valid(0,20,9999,Capacity));
  assert(!d.valid(1,20,6400,Capacity));
  assert(!d.valid(0,0,9999,19));
  auto bad=d;
  bad.rows=UINT64_MAX/2;
  assert(!bad.valid(1,20,UINT64_MAX,Capacity));
  bad=d;bad.shard=UINT64_MAX;
  assert(!bad.valid(0,0,9999,Capacity));
  bad=d;bad.width=0;
  assert(!bad.valid(0,0,9999,Capacity));
  bad=d;bad.stride=41;
  assert(!bad.valid(1,20,9999,Capacity));
  bad=d;bad.offset=UINT64_MAX;
  assert(!bad.valid(0,0,9999,Capacity));
  for(int mode=0;mode<9;++mode) {
    Packets trace;
    Bytes diskbytes(6401,5),out(3200);
    Disk disk{diskbytes};
    Channel net{0,trace};
    disk.fail_read=mode==0;
    disk.fail_wait=mode==1;
    net.fail_wire=mode==2;
    net.fail_header=mode==3;
    if(mode==4)net.send=nullptr;
    if(mode==5)net.reference=nullptr;
    Test t;
    bool ok=t.pack(disk,net,d,0,diskbytes.size(),out.data(),nullptr);
    if(mode<6) {
      assert(!ok && !t.finish(disk,net,nullptr));
      assert(!t.pack(disk,net,d,0,diskbytes.size(),out.data(),nullptr));
    } else {
      assert(ok && t.finish(disk,net,nullptr));
      Channel next{1,trace};
      Disk local{diskbytes};
      Test rx;
      next.flipped=mode==6;
      if(mode==7)trace.front()[0]^=1;
      if(mode==8)trace.back()[0]^=1;
      bool accepted=rx.pack(local,next,d,20,diskbytes.size(),out.data(),nullptr);
      assert(!accepted || !rx.finish(local,next,nullptr));
      assert((mode==8)==accepted);
    }
  }
}
} // namespace
namespace {
template<unsigned N>
void inventory() {
  unsigned tensors=0;
  size_t messages=0,bytes=0,processed=0;
  for(unsigned layer=0;layer<48;++layer) {
    for(bool down : {false,false,true}) {
      const size_t width=down?90:230400, rows=down?1310720:512;
      size_t previous=0;
      const auto accepted=groups<kSlotBytes,N>(rows,width,
          [&](size_t row,size_t count,size_t prefix) {
            assert(row==previous && count>0 && count<=rows-row && prefix<=count);
            assert(prefix*width<=kSlotBytes && prefix==(row+count)*N/8-row*N/8);
            previous+=count;
            ++messages;
            bytes+=prefix*width;
            processed+=count*width;
            return true;
          });
      assert(accepted && previous==rows);
      ++tensors;
    }
  }
  assert(tensors==144 && processed==16986931200ULL && bytes==processed/8*N);
  assert(messages==(N==3?288u:N==5?432u:576u));
  std::printf("%u eighths, %zu messages, %zu bytes\n",N,messages,bytes);
}
}
int main() {
  inventory<3>();inventory<5>();inventory<7>();
  failures();
  many<7>();
  std::printf("paired rows: %llu layouts, %llu copies, %llu bytes, 9 injected failures\n",
      (unsigned long long)shapes,(unsigned long long)cases,(unsigned long long)checked);
}
