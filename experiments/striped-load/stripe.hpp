#pragma once
#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <string_view>

namespace strix_stripes {
using std::size_t;
using std::uint64_t;
inline constexpr size_t packet = size_t{4} << 20;
inline constexpr size_t capacity = size_t{64} << 20;
inline constexpr size_t threshold = 4*packet;
inline constexpr size_t main_slots = 12;
inline constexpr size_t peer_slots = 8;
inline constexpr bool audit = false;
static_assert(main_slots * packet + 12288 <= capacity);
static_assert(peer_slots > 0 && peer_slots <= main_slots);

struct Hello {
    std::array<uint64_t,6> plan{};
    std::array<char,64> id{};
    bool fill(std::string_view sha) {
        if (sha.size() != id.size() ||
            sha.find_first_not_of("0123456789abcdef") != sha.npos) return false;
        plan = {0x5354524950450001ULL, packet, threshold, main_slots, peer_slots, audit};
        std::copy(sha.begin(),sha.end(),id.begin());
        return true;
    }
};
static_assert(sizeof(Hello) == 112);

struct Block {
    size_t start;
    std::array<size_t,2> bytes;
    size_t count() const { return bytes[0] + bytes[1]; }
    size_t offset(int rank) const { return start + (rank ? bytes[0] : 0); }
    // A gather is symmetric. Each side copies only the true bytes. Never
    // put unread host bytes into padding, even for an idle sender.
    struct Link {
        size_t width;
        size_t index;
        std::array<size_t,2> valid;
    };
    template<size_t Max, class Send> bool send(Send step) const {
        static_assert(Max > 0 && Max % 16 == 0);
        const size_t total = std::max(bytes[0],bytes[1]);
        if (!total || total > capacity) return false;
        for (size_t i=0; i<total;) {
            const size_t n = std::min(Max,total-i);
            const size_t width = (n+15)&~size_t{15};
            auto tail = [&](size_t len) { return i<len ? std::min(n,len-i) : 0; };
            if (!step(Link{width,i,{tail(bytes[0]),tail(bytes[1])}})) return false;
            i+=n;
        }
        return true;
    }
};

// Both nodes derive the schedule from the same immutable GGUF and plan.
// The trailing group need not be a multiple of the page or packet size.
template<size_t Unit, size_t A, size_t B, class Step>
bool blocks(size_t size, Step step) {
    static_assert(Unit > 0 && A >= B && B > 0 && A <= capacity/Unit);
    constexpr size_t extent = Unit*(A+B);
    if (!size) return false;
    for (size_t at=0; at<size;) {
        const size_t n = std::min(size-at,extent);
        // Keep the rank boundary page-aligned on the actual model. Clip
        // shortened last groups, including a one-byte residual packet.
        constexpr size_t align = Unit>=4096 ? 4096 : 1;
        const size_t ideal = size_t((uint64_t(n)*A)/(A+B));
        const size_t low = n>B*Unit ? n-B*Unit : 0;
        const size_t part = std::clamp((ideal+align/2)/align*align,
                                       low,std::min(n,A*Unit));
        if (part > A*Unit || n-part > B*Unit || !step(Block{at,{part,n-part}}))
            return false;
        at+=n;
    }
    return true;
}

inline bool valid(int rank, uint64_t length, uint64_t offset, size_t n) {
    return (rank==0 || rank==1) && n && length<=INT64_MAX &&
           offset<=length && n<=length-offset;
}
}  // namespace strix_stripes
