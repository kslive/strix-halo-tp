// Compare the packed TP2 HIP path with a byte-wise CPU join.
// No weights, network interfaces or system services are needed.
#include "src/runtime/distributed/tp_all_reduce.hpp"
#include "src/runtime/distributed/tp_exchange_kernels.hpp"

#include <algorithm>
#include <array>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <stdexcept>
#include <vector>

using namespace gufo::distributed;
using Word = std::uint32_t;
using Ram = std::vector<Word>;
using Entry = TpCommunicator::QueuedPartial;
constexpr size_t capacity = 524288, red = 64;
constexpr Word fill = 0xbabababa;

static void check(bool valid, const char* message) {
  if (!valid) throw std::runtime_error(message);
}
static void gpu(hipError_t code) {
  if (code != hipSuccess) throw std::runtime_error(hipGetErrorString(code));
}
struct Buffer {
  void* p = nullptr;
  explicit Buffer(size_t bytes) { gpu(hipMalloc(&p, bytes)); }
  Buffer(const Buffer&) = delete;
  ~Buffer() { if (p) (void)hipFree(p); }
  void* at(size_t offset = 0) const {
    return static_cast<unsigned char*>(p) + offset;
  }
  void set(const void* data, size_t n) const {
    gpu(hipMemcpy(p, data, n, hipMemcpyHostToDevice));
  }
  void get(void* data, size_t n) const {
    gpu(hipMemcpy(data, p, n, hipMemcpyDeviceToHost));
  }
};
static Ram values(Word seed) {
  Ram x(capacity / 4);
  for (auto& v : x) { seed = seed * 1664525u + 1013904223u; v = seed; }
  x[0] = 0x80000000U;
  x[1] = 0x7fc01234U;
  x[2] = 0xff800000U;
  x[3] = 0;
  return x;
}
struct Checker {
  Ram host[2]{values(19), values(71)};
  Buffer dev[2]{Buffer(capacity), Buffer(capacity)};
  Buffer x{2 * capacity + 2 * red}, y{2 * capacity + 2 * red};
  Buffer arrived{8}, timeout{4}, ticks{8};
  size_t cases = 0, words = 0, rejected = 0;
  Checker() {
    for (unsigned i = 0; i < 2; ++i) dev[i].set(host[i].data(), capacity);
  }
  Entry init(unsigned rank, std::uint64_t flag = 23) {
    arrived.set(&flag, 8);
    gpu(hipMemset(timeout.p, 0, 4));
    gpu(hipMemset(ticks.p, 0, 8));
    Entry q;
    q.peer = static_cast<const float*>(dev[1 - rank].p);
    q.arrived = static_cast<const std::uint64_t*>(arrived.p);
    q.timed_out = static_cast<Word*>(timeout.p);
    q.ms_wait = static_cast<std::uint64_t*>(ticks.p);
    q.value = 23;
    q.wait_ticks = 20000;
    return q;
  }
  static size_t size(const GatherBlock& b) {
    return b.rows * b.cols0 * b.element_bytes;
  }
  static void clear(const Buffer& buf, const GatherBlock& b) {
    gpu(hipMemset(buf.p, 0xba, 2 * size(b) + 2 * red));
  }
  void verify(const Buffer& buf, const GatherBlock& b, bool wrote) {
    const size_t width = b.cols0 * b.element_bytes / 4;
    Ram expected((2 * size(b) + 2 * red) / 4, fill);
    Ram actual(expected.size());
    if (wrote) for (size_t r = 0; r < b.rows; ++r)
      for (unsigned rank = 0; rank < 2; ++rank)
        std::copy_n(host[rank].data() + b.offset / 4 + r * width, width,
                    expected.data() + red / 4 + (2 * r + rank) * width);
    buf.get(actual.data(), 4 * expected.size());
    check(actual == expected, "different output bits or damaged guard");
    if (wrote) words += 2 * size(b) / 4;
  }
  void pair(unsigned rank, size_t n, size_t elt, size_t gap, int fail = 0) {
    GatherBlock a{0, x.at(red), n, 1152, 1152, 4};
    GatherBlock b{size(a) + gap, y.at(red), n * 6, 1152, 1152, elt};
    const auto bytes = b.offset + size(b);
    if (bytes > capacity) return;
    auto q = init(rank, fail == 1 ? kArrivedFailed : fail == 2 ? 22 : 24);
    clear(x, a);
    clear(y, b);
    check(MsJoinPair(q, dev[rank].p, a, b, bytes, rank, nullptr),
          "dual join unexpectedly refused");
    gpu(hipGetLastError());
    gpu(hipDeviceSynchronize());
    Word t = 0;
    timeout.get(&t, 4);
    check(t == (fail == 2), "unexpected timeout state");
    verify(x, a, !fail);
    verify(y, b, !fail);
    ++cases;
  }
  void one(unsigned rank, size_t n, size_t cols, size_t elt) {
    auto q = init(rank);
    GatherBlock a{0, x.at(red), n, cols, cols, elt};
    if (size(a) > capacity) return;
    clear(x, a);
    check(MsFastJoin(q, dev[rank].p, a.out, n, cols, cols, elt, rank, nullptr),
          "single join unexpectedly refused");
    gpu(hipGetLastError());
    gpu(hipDeviceSynchronize());
    verify(x, a, true);
    ++cases;
  }
  void guards() {
    const auto q = init(0);
    GatherBlock a{0, x.at(red), 2, 1152, 1152, 4};
    GatherBlock b{size(a), y.at(red), 12, 1152, 1152, 2};
    const auto bytes = b.offset + size(b);
    auto reject = [&](auto change) {
      auto r = q;
      auto u = a, v = b;
      auto len = bytes;
      unsigned rank = 0;
      void* own = dev[0].p;
      change(r, u, v, len, rank, own);
      check(!MsJoinPair(r, own, u, v, len, rank, nullptr), "invalid accepted");
      ++rejected;
    };
#define BAD(code) reject([]([[maybe_unused]] auto& r, [[maybe_unused]] auto& u, \
  [[maybe_unused]] auto& v, [[maybe_unused]] auto& len, \
  [[maybe_unused]] auto& rank, [[maybe_unused]] auto& own) { code; })
    BAD(r.value = 0); BAD(r.value = kArrivedFailed); BAD(r.peer = nullptr);
    BAD(r.arrived = nullptr); BAD(r.timed_out = nullptr);
    BAD(rank = 2); BAD(own = nullptr); BAD(u.offset = 16);
    BAD(u.rows = 0); BAD(u.rows = 257); BAD(v.cols0 = v.cols1 = 0);
    BAD(u.cols1++); BAD(v.cols1--); BAD(u.element_bytes = 8);
    BAD(v.element_bytes = 1); BAD(u.cols1 = u.cols0 = 5);
    BAD(v.offset--); BAD(v.offset -= 16); BAD(v.offset = len + 16);
    BAD(v.offset -= 16; len -= 16); BAD(v.out = u.out);
    BAD(u.out = own); BAD(v.out = const_cast<float*>(r.peer));
    BAD(v.out = nullptr); BAD(v.out = static_cast<char*>(v.out) + 1);
    BAD(len = 0); BAD(len--); BAD(len += 16); BAD(len = capacity + 16);
#undef BAD
  }
};
int main() try {
  gpu(hipSetDevice(0));
  hipDeviceProp_t prop{};
  gpu(hipGetDeviceProperties(&prop, 0));
  Checker c;
  c.guards();
  for (unsigned rank : {0u, 1u}) {
    for (unsigned n : {1u, 2u, 3u, 4u, 5u, 6u, 7u, 8u, 12u, 16u, 24u, 28u}) {
      for (unsigned elt : {2u, 4u}) {
        for (unsigned gap : {0u, 16u, 128u, 240u, 256u}) c.pair(rank,n,elt,gap);
        for (unsigned cols : {8u, 144u, 1152u, 2560u, 4096u, 65536u})
          c.one(rank, n, cols, elt);
      }
    }
    for (int fail : {1, 2}) c.pair(rank, 4, 2, 0, fail);
  }
  std::printf("%s: %zu HIP cases, %zu words, %zu refused, all passed\n",
              prop.gcnArchName, c.cases, c.words, c.rejected);
  return 0;
} catch (const std::exception& e) {
  std::fprintf(stderr, "check failed: %s\n", e.what());
  return 1;
}
