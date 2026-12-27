#include "strix_rows.hpp"
#include <algorithm>
#include <array>
#include <cassert>
#include <cstdio>
#include <random>
#include <vector>

using Bytes = std::vector<std::uint8_t>;
using strix_rows::Span;

static void check(Span s, std::size_t align, std::mt19937& gen) {
  const auto source_bytes = s.offset + s.rows * s.stride;
  const auto result_bytes = s.rows * s.width;
  Bytes source(source_bytes);
  for (auto& c : source) c = static_cast<std::uint8_t>(gen());
  Bytes packed(result_bytes + 2, 0x7d), scratch(s.width + 2 * align + 2, 0x3e);
  std::size_t calls = 0;
  auto load = [&](std::uint64_t off, void* dst, std::size_t n, std::size_t need) {
    ++calls;
    assert(off % align == 0 && n % align == 0);
    assert(n >= need && n - need < align && n <= scratch.size() - 2);
    assert(off + need <= source_bytes);
    std::memcpy(dst, source.data() + off,
                std::min<std::uint64_t>(source_bytes - off, n));
    return true;
  };
  strix_rows::Stats stats;
  const bool ok = strix_rows::Pack(
      s, source_bytes, align, scratch.data() + 1, scratch.size() - 2,
      packed.data() + 1, result_bytes, load, stats);
  assert(ok && stats.reads == calls && calls == s.rows);
  assert(stats.requested >= result_bytes && stats.requested <= s.rows * s.stride);
  assert(packed.front() == 0x7d && packed.back() == 0x7d);
  assert(scratch.front() == 0x3e && scratch.back() == 0x3e);
  for (std::size_t i = 0; i < s.rows; ++i) {
    assert(!std::memcmp(packed.data() + 1 + i * s.width,
                        source.data() + s.offset + s.column + i * s.stride, s.width));
  }
}

int main() {
  std::mt19937 gen(913);
  for (unsigned i = 0; i < 2048; ++i) {
    const std::size_t a = std::size_t{1} << (gen() % 13);
    const std::size_t width = 1 + gen() % 2048;
    const auto stride = width + 2 * a + gen() % 1000;
    const auto col = i % 2 ? stride - width : gen() % (stride - width + 1);
    check({gen() % 5000, 1 + gen() % 7, stride, col, width}, a, gen);
  }
  for (const std::size_t n : {131072U, 1704960U, 1966080U, 2048000U}) {
    for (const unsigned base : {0U, 1U, 4095U})
      for (int side : {0, 1}) check({base, 3, 2 * n, side * n, n}, 4096, gen);
  }

  std::array<std::uint8_t, 64> a{}, b{};
  strix_rows::Stats stats;
  int reads = 0;
  auto load = [&](std::uint64_t, void*, std::size_t, std::size_t) {
    return ++reads < 2;
  };
  auto run = [&](Span s, std::size_t alignment = 4) {
    return strix_rows::Pack(s, 1000000, alignment, a.data(), a.size(),
                            b.data(), b.size(), load, stats);
  };
  assert(!run({0, 0, 4, 0, 2}));
  assert(!run({0, 1, 0, 0, 2}));
  assert(!run({0, 1, 4, 0, 0}));
  assert(!run({0, 1, 8, 6, 3}));
  assert(!run({0, 1, 8, 9, 1}));
  assert(!run({UINT64_MAX, 2, 16, 0, 8}));
  assert(!run({999999, 1, 2, 0, 1}));
  assert(!run({0, SIZE_MAX, 2, 0, 1}));
  assert(!run({0, 8, 32, 0, 10}));
  assert(!run({0, 1, 8, 2, 4}, 3));
  assert(!run({0, 1, 8, 2, 4}, 0));
  assert(!run({1, 1, 128, 0, 64}, 8));
  assert(!run({1, 1, 8, 0, 8}));
  assert(reads == 0);
  assert(!run({1, 3, 32, 0, 8}));
  assert(reads == 2 && stats.reads == 1);
  std::puts("2072 byte comparisons, 13 invalid layouts and a partial read failure passed");
}
