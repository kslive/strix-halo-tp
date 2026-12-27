#include "strix_ready.hpp"
#include <algorithm>
#include <array>
#include <cassert>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <limits>
#include <thread>

using Word = std::uint64_t;
struct alignas(64) Flag { Word n = 0; };
template <class Probe> static void handshake(Probe probe) {
  constexpr Word rounds = 50000;
  Flag ready, ack;
  Word payload = 0;
  auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(20);
  std::thread writer([&]{
    for (Word i=1;i<=rounds;++i) {
      while (std::atomic_ref(ack.n).load(std::memory_order_acquire) != i-1) {
        if (std::chrono::steady_clock::now() > deadline) std::abort();
        std::this_thread::yield();
      }
      payload = i ^ 0x7ffcU;
      std::atomic_ref(ready.n).store(i,std::memory_order_release);
    }
  });
  for (Word i=1;i<=rounds;++i) {
    while (!probe(&ready.n,i,7))
      if (std::chrono::steady_clock::now() > deadline) std::abort();
    assert(payload == (i ^ 0x7ffcU));
    std::atomic_ref(ack.n).store(i,std::memory_order_release);
  }
  writer.join();
}

int main() {
  using strix_rx::Policy;
  assert(Policy(nullptr)==0 && Policy("")==0 && Policy("60")==0 && Policy("-1")==0);
  assert(Policy("7")==0 && Policy("x")==0 && Policy(" 4")==0 && Policy("00")==0);
  for(unsigned i=0;i<7;i++) {
    char x[2] = {char('0'+i),0};
#ifdef STRIX_RS_BURST
    assert(Policy(x)==i);
#else
    assert(Policy(x)==((i==2||i==5)?0u:i));
#endif
  }
  constexpr Word m=std::numeric_limits<Word>::max();
  std::array<Word,10> cases{0,1,2,63,64,65535,1ull<<32,1ull<<63,m-1,m};
  unsigned n = 0;
  for(Word v:cases) for(Word threshold:cases) for(unsigned probe=0;probe<=16;++probe) {
    Flag f{v};
    const auto expected = unsigned(probe && v>=threshold);
    assert(strix_rx::Probe(&f.n,threshold,probe)==expected);
#ifdef STRIX_RS_BURST
    assert(strix_rs_probe(&f.n,threshold,probe)==expected);
#endif
    assert(f.n==v);
    ++n;
  }
  handshake(strix_rx::Probe);
#ifdef STRIX_RS_BURST
  handshake(strix_rs_probe);
#endif
  std::printf("%u boundary checks and 50000 handshakes per backend passed\n",n);
}
