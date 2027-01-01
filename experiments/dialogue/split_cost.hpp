// SPDX-License-Identifier: MIT
#pragma once
#include <cstddef>

namespace strix::history {
// A speculative fork in an early, short prefix can turn one long prefill
// into two passes. Keep immediate demand and existing checkpoints intact.
// Use the runner's wait threshold for reuse that would justify the split.
struct Candidate {
    std::size_t common, prompt, offset, wait_floor;
    bool single_in_ram, text_only, pending_consumer, pass_support;
};
constexpr bool defer_fork(const Candidate &p) noexcept {
    if (!p.single_in_ram || !p.text_only || p.pending_consumer ||
        p.pass_support || p.offset || !p.common || !p.wait_floor)
        return false;
    return p.common < p.wait_floor && p.common <= p.prompt / 4 &&
           p.prompt / 2 >= p.wait_floor;
}
} // namespace strix::history
