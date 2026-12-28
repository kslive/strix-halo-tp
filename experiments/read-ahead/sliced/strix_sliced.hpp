// SPDX-License-Identifier: MIT
// Dispatch for the half-width FFN on the dense two-host Qwen3.8 27B.
#pragma once
#include <cstddef>
#include <cstdio>
#include <cstdlib>

namespace strix_sliced {
enum class Grid : unsigned { original, two_rows, four_rows, two_tiles };

constexpr Grid schedule(unsigned mode, std::size_t batch, std::size_t m, std::size_t k) {
    if (mode < 1 || mode > 3) return Grid::original;
    if (m == 8704 && k == 5120) {
        if (batch == 5) return mode == 3 ? Grid::two_tiles : Grid::two_rows;
        if (batch == 3 && mode != 1) return Grid::two_tiles;
    }
    if (batch == 5 && m == 5120 && k == 8704 && mode != 1) return Grid::four_rows;
    return Grid::original;
}

inline unsigned option() {
    static const unsigned mode = [] {
        const auto* v = std::getenv("STRIX_FFN27");
        if (!v || v[0] < '1' || v[0] > '3' || v[1] ||
            !std::getenv("GUFO_MS_TP_DECODE27")) return 0u;
        return static_cast<unsigned>(v[0] - '0');
    }();
    return mode;
}

template<unsigned B, Grid Choice>
inline void mark(unsigned mode) {
    static const int once = std::fprintf(stderr,"STRIX_FFN27 %u %u %u\n",mode,B,
                                         static_cast<unsigned>(Choice));
    (void)once;
}

enum class IqGrid : unsigned { original, up3, up6, up7, down5 };

constexpr IqGrid iq_schedule(unsigned mode, std::size_t batch, std::size_t m, std::size_t k) {
    if (mode < 1 || mode > 2) return IqGrid::original;
    if (m == 8704 && k == 5120) {
        if (batch == 3) return IqGrid::up3;
        if (batch == 6) return IqGrid::up6;
        if (batch == 7 && mode == 2) return IqGrid::up7;
    }
    if (mode == 2 && batch == 5 && m == 5120 && k == 8704) return IqGrid::down5;
    return IqGrid::original;
}

inline unsigned iq_option() {
    static const unsigned mode = [] {
        const auto* v = std::getenv("STRIX_IQ27");
        if (!v || v[0] < '1' || v[0] > '2' || v[1] ||
            !std::getenv("GUFO_MS_TP_DECODE27")) return 0u;
        return static_cast<unsigned>(v[0] - '0');
    }();
    return mode;
}

template<IqGrid Choice>
inline void iq_mark(unsigned mode) {
    static const int once = std::fprintf(stderr,"STRIX_IQ27 %u %u\n",mode,
                                         static_cast<unsigned>(Choice));
    (void)once;
}
}  // namespace strix_sliced
