// A reliable-connected send queue reports signaled writes in posting order.
// A registered source must outlive the work request, including grant writes
// posted after the last payload. Only the progress thread touches the ring.
#pragma once
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <stdexcept>
#include <vector>

namespace strix::control {
class Ring {
    struct alignas(64) Row { std::byte bytes[64]; };
    static_assert(sizeof(Row) == 64);
    std::vector<Row> slots_;
    std::size_t first_ = 0, pending_ = 0;
    static constexpr std::uint64_t tag = UINT64_C(0xffffffffffff0000);
public:
    struct Ticket { const void* address; std::uint64_t id; };
    static bool is_control(std::uint64_t id) noexcept { return (id & tag) == tag; }
    void initialize(std::uint32_t count) {
        if (!slots_.empty() || !count || count > 65536U)
            throw std::invalid_argument("control slot count");
        slots_.resize(count);
    }
    void* data() noexcept { return slots_.data(); }
    std::size_t size_bytes() const noexcept { return slots_.size() * sizeof(Row); }
    Ticket take(const void* data, std::uint32_t bytes) {
        if (!data || (bytes != 8 && bytes != 64))
            throw std::invalid_argument("control record size");
        if (pending_ == slots_.size()) throw std::runtime_error("control queue full");
        const auto i = (first_ + pending_) % slots_.size();
        std::memcpy(slots_[i].bytes, data, bytes);
        ++pending_;
        return {slots_[i].bytes, tag | i};
    }
    void complete(std::uint64_t id) {
        if (!pending_ || id != (tag | first_)) throw std::runtime_error("unexpected control completion");
        --pending_;
        first_ = (first_ + 1) % slots_.size();
    }
};
}
