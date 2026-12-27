// Small ready-flag probes for the host thread that owns the RDMA link.
// The caller owns a naturally aligned, live 64-bit flag for the duration
// of the call. Its only concurrent writer uses a system-scope release.
#pragma once
#include <atomic>
#include <cstdint>

#ifdef STRIX_RS_BURST
extern "C" std::uint32_t strix_rs_probe(std::uint64_t*, std::uint64_t, std::uint32_t) noexcept;
#endif
namespace strix_rx {
static_assert(std::atomic_ref<std::uint64_t>::is_always_lock_free);

#if defined(__GNUC__)
__attribute__((noinline))
#endif
inline std::uint32_t Probe(std::uint64_t* word, std::uint64_t value,
                           std::uint32_t count) noexcept {
  const std::atomic_ref<std::uint64_t> flag(*word);
  for (std::uint32_t i = 0; i != count; ++i) {
#if defined(__i386__) || defined(__x86_64__)
    __builtin_ia32_pause();
#endif
    if (flag.load(std::memory_order_acquire) >= value) return 1;
  }
  return 0;
}
inline unsigned Policy(const char* setting) noexcept {
  if (!setting || !setting[0] || setting[1]) return 0;
  switch (setting[0]) {
    case '1': return 1;
    case '3': return 3;
    case '4': return 4;
    case '6': return 6;
#ifdef STRIX_RS_BURST
    case '2': return 2;
    case '5': return 5;
#endif
    default: return 0;
  }
}
} // namespace strix_rx
