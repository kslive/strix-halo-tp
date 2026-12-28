// SPDX-License-Identifier: MIT
// Greedy two-rank DFlash. The target still checks every proposed prefix.
#pragma once
#include <algorithm>
#include <array>
#include <cmath>

namespace strix_dflash {

struct Costs {
    double rate;                       // emitted tokens per millisecond
    std::array<double, 8> cycle_ms;     // anchor alone through anchor + 7 drafts
};

struct Policy {
    unsigned family, mode;
    explicit operator bool() const {
        return family >= 1 && family <= 4 && mode >= 1 && mode <= 3;
    }
};

inline Policy parse(const char* s) {
    if (!s || s[0] < '1' || s[0] > '4' || s[1] < '1' || s[1] > '3' || s[2])
        return {};
    return {unsigned(s[0] - '0'), unsigned(s[1] - '0')};
}

// At each width, survival is the probability that the complete prefix
// survives. Summing those probabilities gives the expected extra tokens.
// Mode 1 charges the measured long-run price for every extra millisecond.
// Mode 2 adjusts half that price using the model's existing session estimate.
// Mode 3 maximises the rate for this cycle, including the anchor and drafter.
template<class Estimate>
inline int choose(Policy p, const Costs& costs, int drafts, int fallback,
                  double session_rate, unsigned context, const Estimate& estimate) {
    if (!p || drafts < 1 || drafts > 7 || context > 8192 ||
        !std::isfinite(costs.rate) || costs.rate <= 0 ||
        !std::isfinite(costs.cycle_ms[0]) || costs.cycle_ms[0] <= 0)
        return fallback;
    double price = costs.rate;
    if (p.mode == 2) {
        if (!std::isfinite(session_rate) || session_rate <= 0)
            return fallback;
        price *= 0.5 + 0.5 * std::clamp(session_rate / costs.rate, 0.5, 1.5);
    }
    const double scale = double(context) / 4096.0;
    const double anchor = costs.cycle_ms[0] + scale * 0.1;
    double best = p.mode == 3 ? 1.0 / anchor : 0.0;
    double survival = 1, extra = 0;
    int width = 0;
    for (int w = 1; w <= drafts; ++w) {
        const double q = estimate(w - 1);
        if (!(q >= 0.0 && q <= 1.0) || !std::isfinite(costs.cycle_ms[w]) ||
            costs.cycle_ms[w] < costs.cycle_ms[w - 1])
            return fallback;
        survival *= q;
        extra += survival;
        // Keep the upstream verifier's context term for a single session.
        const double ms = costs.cycle_ms[w] + scale * (0.1 + 0.02 * w);
        const double score = p.mode == 3 ? (1.0 + extra) / ms
                                         : extra - price * (ms - anchor);
        if (score > best) {
            best = score;
            width = w;
        }
    }
    return width;
}
}  // namespace strix_dflash
