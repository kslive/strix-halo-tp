// SPDX-License-Identifier: MIT
#pragma once
#include "pages.hpp"
namespace st::pages {
struct MatrixReport {
    Text sweep,repeat;
    size_t answers{};
};
MatrixReport projection_trials(const Json& data,bool ru);
struct ExchangeReport {
    std::map<Text,Text> tables;
    Text chart;
    size_t answers{};
};
ExchangeReport exchange_trials(const Json& data,bool ru);
struct LongTables { Text first, second, extension; };
LongTables long_exchanges(const Json& data,bool ru);
struct ProjectionReport {
    Text comparison, chart;
    size_t answers{};
};
ProjectionReport projections(const Json& trials,bool ru);
} // namespace st::pages
