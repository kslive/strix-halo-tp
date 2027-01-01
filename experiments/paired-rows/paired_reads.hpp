#pragma once
#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <limits>
#include <span>
#include <string>
#include <string_view>

namespace gufo::distributed {
class TpCommunicator;
}

namespace strix_qrows {
// Both ranks must use the same build. The scope lasts only for Model::Load.
// Rank zero has more sequential read bandwidth on the target pair.
using Peer = gufo::distributed::TpCommunicator;
constexpr unsigned kEighths = 7;
constexpr bool kCheck = false;
constexpr size_t kSlotBytes = size_t{32} << 20;
constexpr size_t kSlots = 4;
constexpr size_t kReserve = kSlots * kSlotBytes;
struct Binding {
  Binding(Peer*, const std::string&);
  ~Binding();
  Binding(const Binding&) = delete;
  Binding& operator=(const Binding&) = delete;
  bool active = false;
};

struct Header {
  std::array<uint64_t,5> plan{};
  std::array<char,64> id{};
  bool fill(std::string_view digest, unsigned parts, bool check) {
    if (!parts || parts >= 8 || digest.size() != id.size() ||
        digest.find_first_not_of("0123456789abcdef") != digest.npos)
      return false;
    plan = {0x5153545249580001ULL, parts, kSlotBytes, kSlots, check};
    std::copy(digest.begin(), digest.end(), id.begin());
    return true;
  }
};
static_assert(sizeof(Header) == 104);
struct Layout {
  uint64_t shard, offset, rows, stride, width;
  bool valid(unsigned rank, uint64_t column, uint64_t length,
             size_t capacity) const {
    return rank <= 1 && shard <= UINT32_MAX && width && width <= capacity &&
           width <= stride / 2 &&
           width * 2 == stride && column == width * rank && rows &&
           offset <= length && rows <= (length - offset) / stride &&
           rows <= std::numeric_limits<size_t>::max() / stride;
  }
};

// Split a bounded group into a dual-destination prefix on the fast reader
// and a suffix independently loaded by each rank. Carry rounding across
// groups so a short final group never changes the number of relayed rows.
template<size_t Capacity, unsigned Parts, class Emit>
bool groups(size_t rows, size_t width, Emit emit) {
  static_assert(Parts > 0 && Parts < 8 && Capacity <= SIZE_MAX / 8);
  if (!width || width > Capacity || !rows || rows > SIZE_MAX / width)
    return false;
  const size_t group = Capacity / width * 8 / Parts;
  size_t carry = 0;
  for (size_t first = 0; first < rows;) {
    const size_t n = std::min(rows - first, group);
    const size_t prefix = n / 8 * Parts + ((n % 8) * Parts + carry) / 8;
    carry = ((n % 8) * Parts + carry) % 8;
    if (prefix > n || prefix > Capacity / width || !emit(first,n,prefix))
      return false;
    first += n;
  }
  return true;
}

template<class Upload, class Channel, size_t Capacity = kSlotBytes,
         size_t Slots = kSlots, unsigned Parts = kEighths, bool Check = kCheck>
class Pipeline {
  static_assert(Slots && Slots <= SIZE_MAX / Capacity);
  using Range = typename Upload::ColumnRange;
  struct Job {
    uint64_t ready = 0;
    char* own = nullptr;
    size_t bytes = 0;
  };
  std::array<Job, Slots> queue_{};
  size_t head_ = 0, pending_ = 0;
  bool failed_ = false, closed_ = false;

  bool front(Upload& disk, Channel& link, std::string* err) {
    const auto& job = queue_[head_];
    if ((!link.rank || Check) && !disk.Wait(job.ready, err))
      return false;
    char* packet = link.rank ? job.own : link.send + head_ * Capacity;
    if (!link.transfer(packet,job.bytes,err)) return false;
    if constexpr (Check) {
      if (!link.compare(job.own,link.reference + head_ * Capacity,
                        job.bytes,err)) return false;
    }
    ++messages;
    forwarded += job.bytes;
    head_ = (head_ + 1) % Slots;
    --pending_;
    return true;
  }
public:
  uint64_t tensors = 0, messages = 0, forwarded = 0, total = 0;
  bool pack(Upload& disk, Channel& link, const Layout& d, uint64_t column,
            uint64_t length, char* dest, std::string* err) {
    if (closed_ || failed_) return false;
    failed_ = true;
    if (!dest || (!link.rank && !link.send) || (Check && !link.reference) ||
        !d.valid(link.rank,column,length,Capacity) ||
        d.rows * d.width > UINT64_MAX - total) {
      if (err) *err = "invalid paired expert slice";
      return false;
    }
    const std::array<uint64_t,6> info{
        tensors,d.shard,d.offset,d.rows,d.stride,d.width};
    if (!link.agree(info.data(),sizeof(info),err)) return false;
    const Range local{static_cast<size_t>(column),static_cast<size_t>(d.width)};
    const Range remote{static_cast<size_t>(d.width),static_cast<size_t>(d.width)};
    const std::span<const Range> own(&local,1);
    const std::span<const Range> peer(&remote,1);
    bool ok = groups<Capacity,Parts>(d.rows,d.width,
        [&](size_t row,size_t count,size_t prefix) {
      if (prefix && pending_ == Slots && !front(disk,link,err))
        return false;
      const uint64_t off = d.offset + row * d.stride;
      char* here = dest + row * d.width;
      const size_t bytes = prefix * d.width;
      if (prefix) {
        const size_t slot = (head_ + pending_) % Slots;
        if (!link.rank &&
            !disk.CopyColumns(d.shard,off,prefix,d.stride,own,here,err,
                              peer,link.send + slot * Capacity))
          return false;
        if constexpr (Check) {
          if (!disk.CopyColumns(d.shard,off,prefix,d.stride,own,
                                link.reference + slot * Capacity,err))
            return false;
        }
        queue_[slot] = {disk.Position(),here,bytes};
        ++pending_;
      }
      return prefix == count ||
             disk.CopyColumns(d.shard,off + prefix * d.stride,count - prefix,
                              d.stride,own,here + bytes,err);
    });
    if (!ok) return false;
    ++tensors;
    total += d.rows * d.width;
    failed_ = false;
    return true;
  }
  bool finish(Upload& disk, Channel& link, std::string* err) {
    if (failed_ || closed_) return false;
    closed_ = true;
    while (pending_) if (!front(disk,link,err)) return false;
    const std::array<uint64_t,4> end{tensors,messages,forwarded,total};
    return link.agree(end.data(),sizeof(end),err);
  }
};
}  // namespace strix_qrows
