// Read only this rank's slice of large expert rows. The caller supplies
// scratch for one aligned read and independent storage for the packed result.
#pragma once
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <limits>

namespace strix_rows {
struct Span {
  std::uint64_t offset;   // file offset of the first full row
  std::size_t rows;
  std::size_t stride;     // source row bytes
  std::size_t column;     // first requested byte within a row
  std::size_t width;      // number of requested bytes per row
};

struct Stats {
  std::uint64_t reads = 0;
  std::uint64_t requested = 0;
};

// A fallback is always possible until the caller submits the GPU copy.
// On failure the output may be partly written and must be discarded.
template<class Read>
bool Pack(Span s, std::uint64_t file_size, std::size_t align,
          void* scratch, std::size_t scratch_bytes,
          void* out, std::size_t capacity, Read&& read, Stats& stats) {
  if (!scratch || !out || scratch == out || !align || (align & (align - 1)) ||
      !s.rows || !s.width || !s.stride || s.offset > file_size ||
      s.rows > (file_size - s.offset) / s.stride ||
      s.column > s.stride || s.width > s.stride - s.column ||
      s.rows > capacity / s.width || scratch_bytes < align ||
      s.width > scratch_bytes || s.width > std::numeric_limits<std::size_t>::max() - (align - 1))
    return false;
  auto* dst = static_cast<std::uint8_t*>(out);
  for (std::size_t i = 0; i < s.rows; ++i) {
    const std::uint64_t start = s.offset + std::uint64_t(i) * s.stride + s.column;
    const auto skip = static_cast<std::size_t>(start & (align - 1));
    const auto required = skip + s.width;
    if (required > scratch_bytes) return false;
    const auto extra = (-required) & (align - 1);
    if (extra > scratch_bytes - required) return false;
    const auto n = required + extra;
    if (n > s.stride || !read(start - skip, scratch, n, required)) return false;
    ++stats.reads;
    stats.requested += n;
    std::memcpy(dst + i * s.width,
                static_cast<const std::uint8_t*>(scratch) + skip, s.width);
  }
  return true;
}
}  // namespace strix_rows
