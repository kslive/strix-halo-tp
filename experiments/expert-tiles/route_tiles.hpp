// SPDX-License-Identifier: MIT
#pragma once
#include "ggml.h"
#include <cstdint>
#include <cstdlib>
#include <cstring>

namespace strix_tiles {

enum class Mode { off, on, trace, wide, wide_trace };
inline bool wider(Mode mode) { return mode == Mode::wide || mode == Mode::wide_trace; }
inline bool log_mode(Mode mode) { return mode == Mode::trace || mode == Mode::wide_trace; }
inline Mode parse(const char * value, bool other) {
    if (!value || other) return Mode::off;
    if (std::strcmp(value, "wide") == 0) return Mode::wide;
    if (std::strcmp(value, "widetrace") == 0) return Mode::wide_trace;
    if (std::strcmp(value, "1") == 0) return Mode::on;
    if (std::strcmp(value, "trace") == 0) return Mode::trace;
    return Mode::off;
}
// Match the lifetime of the pipeline cache. Keep legacy experiments independent.
inline Mode mode() {
    static const Mode value = parse(std::getenv("STRIX_EXPERT_TILES"),
        std::getenv("GGML_MS_CM146") || std::getenv("GGML_MS_SPARSE144"));
    return value;
}
inline bool supports(ggml_type t) {
    return t == GGML_TYPE_IQ1_M || t == GGML_TYPE_IQ1_S || t == GGML_TYPE_IQ2_XXS ||
           t == GGML_TYPE_IQ2_XS || t == GGML_TYPE_IQ2_S;
}
// Eight routes for 256 experts yield four rows per expert at N=128.
// Changing the tile never changes the routing IDs or the reduction length.
inline bool eligible(const ggml_tensor * w, const ggml_tensor * x, const ggml_tensor * ids, bool large = false) {
    if (!w || !x || !ids || !supports(w->type) || x->type != GGML_TYPE_F32 ||
        ids->type != GGML_TYPE_I32 || w->ne[2] != 256 || w->ne[3] != 1 ||
        x->ne[0] != w->ne[0] || x->ne[2] != ids->ne[1] || x->ne[3] != 1 ||
        ids->ne[0] != 8 || ids->ne[1] < 32 || ids->ne[1] > 512 ||
        ids->ne[2] != 1 || ids->ne[3] != 1 || ids->nb[0] != 4 ||
        ids->nb[1] < 32 || ids->nb[1] % 4 != 0 || ids->nb[1] / 4 > 65535) return false;

    if (w->ne[0] == 6144 && w->ne[1] == 1024 && x->ne[1] == 1) {
        return w->type != GGML_TYPE_IQ2_S;
    }
    if (w->ne[0] == 1024 && w->ne[1] == 6144 && x->ne[1] == 8) {
        // IQ2_S down loses its consistent margin on larger batches.
        return w->type != GGML_TYPE_IQ1_S && (large || w->type != GGML_TYPE_IQ2_S || ids->ne[1] <= 256);
    }
    return false;
}
// The optional KHR tile is appended to the normal set. Its selector tag is
// used solely to keep it out of the default selector's large-tile search.
template <class Pipelines>
inline bool available(const Pipelines & options, bool large = false) {
    if (options.size() < 2) return false;
    const auto & p = options.back();
    return p.align == 32 && p.narrow_n_max == 2 && p.aligned &&
           p.aligned->wg_denoms[0] == (large ? 64u : 32u) && p.aligned->wg_denoms[1] == 16 &&
           p.aligned->wg_denoms[2] == 1;
}
inline uint32_t ordinary_width(uint32_t n, bool added) {
    // When the prefill tile is registered, tiny operations must keep using
    // the same standard pipeline they used before registration.
    return added && n <= 2 ? 3 : n;
}
} // namespace strix_tiles
