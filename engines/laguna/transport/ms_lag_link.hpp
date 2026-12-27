#pragma once
#include <cstddef>
#include <cstdint>

// Narrow internal ABI between Laguna and the isolated transport DSO.
// Each opaque pointer owns a two-rank communicator on GPU 0.
#define MS_LAG_PUBLIC __attribute__((visibility("default")))
extern "C" {
MS_LAG_PUBLIC void* ms_lag_open(int fd, std::uint32_t rank, const char* dev) noexcept;
MS_LAG_PUBLIC void ms_lag_close(void* ctx) noexcept;
MS_LAG_PUBLIC void ms_lag_abort(void* ctx) noexcept;
MS_LAG_PUBLIC bool ms_lag_begin(void* ctx, std::uint64_t scope) noexcept;
MS_LAG_PUBLIC bool ms_lag_end(void* ctx, std::uint64_t scope) noexcept;
MS_LAG_PUBLIC bool ms_lag_gather(void* ctx, const void* src, void* dst,
    std::size_t rows, std::size_t half_cols, void* stream, bool later) noexcept;
MS_LAG_PUBLIC bool ms_lag_finish(void* ctx, void* stream) noexcept;
MS_LAG_PUBLIC bool ms_lag_sum(void* ctx, float* dst, std::size_t n, void* stream) noexcept;
}
