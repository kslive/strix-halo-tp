// SPDX-License-Identifier: MIT
// Build one DFlash price table from each family of measured TP2 cycles.
#include <algorithm>
#include <array>
#include <cstdint>
#include <iomanip>
#include <iostream>
#include <locale>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

namespace {
using u64 = std::uint64_t;
struct Bin {
    std::vector<u64> total;
    u64 emitted = 0, elapsed = 0;
    void record(u64 tokens, u64 time) {
        total.push_back(time);
        emitted += tokens;
        elapsed += time;
    }
    double median() {
        if (total.empty()) return 0;
        std::sort(total.begin(), total.end());
        const auto n = total.size();
        return double(total[n / 2] + total[(n - 1) / 2]) / 2000.0;
    }
};
using Grid = std::array<Bin, 8>;
void fit(Grid& grid, std::ostream& out) {
    double sw = 0, sx = 0, sy = 0, sxx = 0, sxy = 0;
    std::array<double, 8> median{};
    u64 emitted = 0, elapsed = 0;
    unsigned support = 0;
    for (unsigned i = 0; i < 8; ++i) {
        auto& b = grid[i];
        emitted += b.emitted;
        elapsed += b.elapsed;
        median[i] = b.median();
        if (b.total.size() < 5) continue;
        ++support;
        // A very common width should not determine the entire slope.
        const double weight = double(std::min<size_t>(b.total.size(), 80));
        sw += weight;
        sx += weight * i;
        sy += weight * median[i];
        sxx += weight * i * i;
        sxy += weight * i * median[i];
    }
    if (support < 3 || emitted < 500 || !elapsed || sw * sxx <= sx * sx)
        throw std::runtime_error("insufficient width coverage");
    const double slope = (sw * sxy - sx * sy) / (sw * sxx - sx * sx);
    const double base = (sy - slope * sx) / sw;
    const double price = 1000. * double(emitted) / double(elapsed);
    if (!(base >= 1 && base <= 160 && slope > 0 && slope < 40 &&
          price > 0 && price <= 2))
        throw std::runtime_error("unexpected cycle scale");
    double prev = 0;
    out << "    {" << price << ", {";
    for (unsigned i = 0; i < 8; ++i) {
        const auto n = grid[i].total.size();
        const double k = n < 5 ? 0 : double(n) / (double(n) + 12.);
        // Shrink each median toward the fitted line. Interpolate sparse
        // bins and keep the total cost non-decreasing with verified rows.
        const double cost = std::max(prev, k * median[i] + (1 - k) * (base + slope * i));
        if (!(cost >= 1 && cost <= 250)) throw std::runtime_error("cycle cost");
        out << (i ? ", " : "") << cost;
        prev = cost;
    }
    out << "}},\n";
}
} // namespace

int main() try {
    std::locale::global(std::locale::classic());
    std::array<Grid, 4> bins;
    std::string line;
    unsigned count = 0;
    while (std::getline(std::cin, line)) {
        if (++count > 100000 || line.size() > 84 ||
            line.find_first_not_of("0123456789 ") != std::string::npos)
            throw std::runtime_error("invalid input");
        std::istringstream row(line);
        unsigned id = 0, width = 0, emit = 0;
        u64 prep = 0, verify = 0, finish = 0;
        std::string extra;
        if (!(row >> id >> width >> emit >> prep >> verify >> finish) || row >> extra ||
            id < 1 || id > 4 || width < 1 || width > 8 || emit < 1 || emit > width ||
            prep > 10000000 || verify > 10000000 || finish > 10000000 || !verify)
            throw std::runtime_error("bad counter row");
        bins[id - 1][width - 1].record(emit, prep + verify + finish);
    }
    if (!std::cin.eof()) throw std::runtime_error("read failed");
    std::ostringstream result;
    result << std::fixed << std::setprecision(9)
           << "// SPDX-License-Identifier: MIT\n"
              "// Generated with fit.cpp from cycles.txt. Families are A3B, Uncensored, Q2 and Q4.\n"
              "#pragma once\n#include \"strix_dflash.hpp\"\n"
              "namespace strix_dflash {\ninline constexpr Costs tables[] = {\n";
    for (auto& b : bins) fit(b, result);
    result << "};\n}  // namespace strix_dflash\n";
    std::cout << result.str();
    return std::cout.good() ? 0 : 1;
} catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
}
