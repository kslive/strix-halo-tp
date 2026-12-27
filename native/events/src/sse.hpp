#pragma once
#include <cstddef>
#include <cstdint>
#include <cstring>

struct Scan {
    std::size_t used;
    unsigned char skip, boundary, done, cr;
    unsigned char line[65536];
};
using visit = void(*)(void *, const unsigned char *, std::size_t);

extern "C" std::size_t station_scan_size() noexcept;
extern "C" void station_scan(Scan*,const unsigned char*,std::size_t,void*,visit) noexcept;
