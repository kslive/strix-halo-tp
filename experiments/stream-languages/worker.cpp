// Same packet protocol as worker.py. One state per completion.
#include <algorithm>
#include <array>
#include <cstdint>
#include <cstdlib>
#include <cstdio>
#include <cstring>
#include <string_view>
#include <vector>

using Bytes = std::vector<char>;
struct Scan {
    std::array<char, 65536 + 64> carry;
    std::size_t kept = 0;
    unsigned events = 0;
    bool done = false;

    static bool sentinel(std::string_view s) {
        if (s.size() < 11 || s.substr(0,5) != "data:") return false;
        s.remove_prefix(5);
        if (!s.empty() && s.back() == '\r') s.remove_suffix(1);
        while (!s.empty() && (s.front() == ' ' || s.front() == '\t')) s.remove_prefix(1);
        while (!s.empty() && (s.back() == ' ' || s.back() == '\t')) s.remove_suffix(1);
        return s == "[DONE]";
    }

    unsigned char feed(const Bytes& data) {
        std::memcpy(carry.data() + kept, data.data(), data.size());
        const auto n = kept + data.size();
        const std::string_view all(carry.data(), n);
        bool safe = false;
        for (std::size_t left = 0;;) {
            const auto nl = all.find('\n', left);
            if (nl == all.npos) break;
            if (!done) done = sentinel(all.substr(left, nl-left));
            if (nl >= kept && ((nl && all[nl-1] == '\n') ||
                 (nl > 1 && all[nl-1] == '\r' && all[nl-2] == '\n'))) {
                ++events;
                safe = (nl+1 == n);
            }
            left = nl+1;
        }
        kept = std::min(n, std::size_t(64));
        std::memmove(carry.data(), carry.data() + n - kept, kept);
        return static_cast<unsigned char>(((events & 63u) << 2) | (done ? 2 : 0) | unsigned(safe));
    }
};

static void send32(std::uint32_t x) {
    for (int i=0; i<4; ++i) if (std::putchar((x >> (i*8)) & 255) == EOF) std::exit(2);
    if (std::fflush(stdout)) std::exit(2);
}

static void send8(int x) {
    if (std::putchar(x) == EOF || std::fflush(stdout)) std::exit(2);
}

static bool read32(std::uint32_t& x) {
    unsigned char p[4];
    auto k = std::fread(p,1,4,stdin);
    if (k == 0 && std::feof(stdin)) return false;
    if (k != 4) std::exit(2);
    x = 0;
    for (int i=0; i<4; ++i) x |= std::uint32_t(p[i]) << (8*i);
    return true;
}

#if defined(__GNUC__)
__attribute__((noinline))
#endif
static std::uint32_t replay(const std::vector<Bytes>& packets) {
    Scan state;
    std::uint32_t value = 0;
    for (auto& data:packets) value += state.feed(data);
    return value;
}

int main() {
    std::uint32_t reps, size;
    if (!read32(reps) || reps > 10000) return 2;
    std::vector<Bytes> packets;
    std::size_t total = 0;
    Scan state;
    for (;;) {
        if (!read32(size)) return reps ? 2 : 0;
        if (size > 65536) return 2;
        if (size == 0) {
            if (reps) break;
            state.kept = state.events = 0;
            state.done = false;
            send8(0);
            continue;
        }
        Bytes data(size);
        if (std::fread(data.data(),1,size,stdin) != size) return 2;
        if (reps) {
            total += size;
            if (total > 16777216 || packets.size() >= 65536) return 2;
            packets.push_back(std::move(data));
        } else {
            send8(state.feed(data));
        }
    }
    send8('R');
    while (std::getchar() == 'G') {
        std::uint32_t value = 0;
        for (std::uint32_t i=0; i<reps; ++i) {
#if defined(__GNUC__)
            asm volatile ("" : : : "memory");
#endif
            value += replay(packets);
        }
        send32(value);
    }
}
