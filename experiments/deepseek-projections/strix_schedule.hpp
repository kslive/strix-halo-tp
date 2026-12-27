// SPDX-License-Identifier: MIT
// Optional TP2 projection schedule. No user prompts, persistent buffers or
// modified files are needed. Slot order: output A, output B, query B.
#pragma once
#include <cstdint>
namespace strix_dense {
struct Shape {
    uint32_t rows, cols, group, x_stride, slices;
    constexpr uint64_t bytes() const { return uint64_t(rows) * (cols / 32) * 34; }
};
inline constexpr Shape spec[] = {
    {4096,4096,1024,16384,8}, {2560,8192,2560,8192,8}, {16384,1280,16384,1280,4}
};
struct Slot {
    const void* original = nullptr;
    void* packed = nullptr;
    unsigned layout = 0;
};
struct Plan {
    int mode = 0;
    Slot layer[40][3]{};
    uint64_t reserved = 0;
    uint64_t uses[3]{};
};
// The launch returns -1 for fallback, 0 for an enqueued operation,
// and 1 for an error. A failed operation is never retried in flight.
int execute(int index, int n, const Slot& slot, const float* x, float* y);
int encode(int index, const Slot& slot);
inline constexpr unsigned packing[3] = {2,2,2};
inline constexpr int plain[3][6] = {
    {0,5,0,0,0,0},
    {0,5,5,0,0,0},
    {0,5,0,0,0,0}
};
inline constexpr int both[3][6] = {
    {4,4,0,0,0,0},
    {4,4,5,0,0,0},
    {4,4,4,0,0,0}
};

} // namespace strix_dense
