// Recompute table cells and the HIP chart from anonymous measurements.
#pragma once
#include "pages.hpp"
namespace st::pages {
struct PairReport {
    Text transfer, width, second, current, clocks, chart;
    size_t answers{};
};
PairReport pair_report(const Json& streams,const Json& profile,bool ru);
}
