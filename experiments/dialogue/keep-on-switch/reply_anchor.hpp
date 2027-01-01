// SPDX-License-Identifier: MIT
#pragma once
#include <cstddef>
#include <span>
#include <algorithm>
#include <functional>
#include <utility>

namespace strix::history {
// Shift only the cost of a short text continuation with a retained fallback.
// A real checkpoint remains required. No partial state or new lookup key.
struct Turn {
    std::size_t cached, boundary, prompt;
    bool single, ram, disk, adapted, extra_input, ordinary;
};
inline constexpr std::size_t gap = 64;

template<class Present>
bool defer_copy(Turn t, Present present) noexcept {
    if (!t.single || !t.ram || t.disk || t.adapted || t.extra_input || !t.ordinary)
        return false;
    if (!t.cached || t.boundary <= t.cached || t.boundary > t.prompt ||
        t.prompt - t.cached > gap)
        return false;
    try {
        return present(t.cached, t.cached > gap ? t.cached-gap : std::size_t{1});
    } catch (...) {
        return false;
    }
}

// A deferred copy can use normal continuation admission. A new message
// must match the complete input, including its framing, before it counts.
template<class T>
bool substitutes(bool owed, const T& prompt, const T& live) noexcept {
    return owed && !prompt.empty() && live.size() > prompt.size() &&
           live.size() - prompt.size() <= gap &&
           std::equal(prompt.begin(), prompt.end(), live.begin());
}

// Count a branch only when the slot actually changes hands. The record
// still represents generated state. This changes its retention role only.
constexpr bool on_handoff(bool background, bool replacement,
                          std::size_t cached, std::size_t prompt) noexcept {
    return !background && replacement && cached != 0 && cached < prompt &&
           prompt - cached <= gap;
}

// A prompt may already have published a checkpoint before commit. Delay
// its optional extra frontier too, if the full input is still covered.
template<class T, class Present>
bool can_wait(bool owed, bool single, bool ram, bool disk, bool adapted, bool extra,
              const T& prompt, const T& live, Present present) noexcept {
    if (!single || !ram || disk || adapted || extra || !substitutes(true, prompt, live))
        return false;
    if (owed)
        return true;
    try {
        return present(prompt.size(), live.size()>gap ? live.size()-gap : std::size_t{1});
    } catch (...) {
        return false;
    }
}

// Preserve just one pending capture. Never run it on a live continuation.
// The caller owns the slot mutex, then releases it to perform a cold handoff.
// The engine still validates the borrowed location before reading that slot.
class Pending {
public:
    using Task = std::function<void()>;
    static constexpr std::size_t limit = 65536;
    void stage(Task next){ work_ = std::move(next); }
    [[nodiscard]] Task take(bool cold, bool indexed) noexcept {
        auto task = std::exchange(work_, Task{});
        if (!cold || !indexed)
            return {};
        return task;
    }
    void clear() noexcept { work_ = nullptr; }
private:
    Task work_;
};
} // namespace strix::history
