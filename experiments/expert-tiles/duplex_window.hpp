// SPDX-License-Identifier: MIT
#pragma once
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstring>

namespace strix_frames {
constexpr std::size_t frame = 131072;
constexpr std::size_t hidden = 6144;
constexpr std::size_t cap = hidden * 2 * 2048;
enum class Mode { off, verify, run };
inline Mode parse(const char * value) {
    if (!value) return Mode::off;
    if (std::strcmp(value, "verify") == 0) return Mode::verify;
    if (std::strcmp(value, "on") == 0) return Mode::run;
    return Mode::off;
}
inline bool eligible(std::size_t bytes) {
    return bytes > frame && bytes <= cap && bytes % (hidden * 2) == 0;
}

// At most two posted sends. The receiving end already has eight posted buffers.
// Both ranks execute exactly the same ordered schedule. The sole thread that
// owns the stream encodes, consumes and validates every record in order.
template<class Issue, class Finish, class Read>
bool exchange(std::size_t bytes, Issue issue, Finish finish, Read read) {
    if (!eligible(bytes)) return false;
    const auto count = (bytes + frame - 1) / frame;
    auto length = [bytes](std::size_t i) { return std::min(frame, bytes - i*frame); };
    if (!issue(0, 0, length(0)) || !issue(1, frame, length(1))) return false;
    for (std::size_t i = 0; i < count; ++i) {
        const unsigned slot = unsigned(i % 2);
        // Keep the NIC busy while the CPU processes a previously received frame.
        // Reuse the slot only after observing the matching send completion.
        if (!finish(slot)) return false;
        if (i + 2 < count && !issue(slot, (i+2)*frame, length(i+2))) return false;
        if (!read(i*frame, length(i))) return false;
    }
    return true;
}
} // namespace strix_frames
