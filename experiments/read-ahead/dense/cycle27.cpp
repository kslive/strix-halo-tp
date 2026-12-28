// SPDX-License-Identifier: MIT
// One row per paired DFlash step: total rows, emitted tokens, rank 0 us, rank 1 us.
// The fit proposes a scale to test. Only separate runs without tracing measure speed.
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <iomanip>
#include <iostream>
#include <locale>
#include <sstream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

namespace {
constexpr std::array<double, 7> penalty{0., .02, .045, .08, .14, .20, .29};

struct Samples {
    std::vector<int> first, second, slow;
    std::size_t emitted = 0;
    void add(int tokens, int a, int b) {
        first.push_back(a);
        second.push_back(b);
        slow.push_back(std::max(a, b));
        emitted += static_cast<std::size_t>(tokens);
    }
};
using Grid = std::array<Samples, 8>;

Grid read(std::istream& in, bool session = false) {
    std::size_t done = 0;
    int offset = 0;
    Grid bins;
    std::string line, extra;
    while (std::getline(in, line)) {
        int width, tokens, a, b;
        std::istringstream row(line);
        if (!(row >> width >> tokens >> a >> b) || (row >> extra) ||
            width < 1 || width > 8 || tokens < 1 || tokens > width + (session && !offset ? 1 : 0) ||
            std::min(a, b) <= 0 || std::max(a, b) > 2500000)
            throw std::runtime_error("invalid paired timing");
        if (session) {
            // The one-token warm-up precedes ten answers of length 320. The
            // initial call can also return the token from the prompt frontier.
            // At the other end a short remaining budget can force narrow calls.
            const int remaining = (done ? 320 : 1) - offset;
            if (done >= 11 || tokens > remaining)
                throw std::runtime_error("unexpected request boundary");
            const bool interior = offset && remaining >= 8;
            if (tokens == remaining) { ++done; offset = 0; }
            else offset += tokens;
            if (!interior) continue;
        }
        bins.at(static_cast<std::size_t>(width - 1)).add(tokens, a, b);
    }
    if (session && (done != 11 || offset)) throw std::runtime_error("partial session");
    if (in.bad()) throw std::runtime_error("reading paired timings");
    return bins;
}

double midpoint(std::vector<int> v) {
    if (v.empty()) throw std::runtime_error("empty timing bin");
    std::sort(v.begin(), v.end());
    return (v[v.size() / 2] + v[(v.size() - 1) / 2]) / 2000.;
}

struct Fit {
    double base, scale, rms;
};

Fit estimate(const Grid& bins) {
    // Relative time at k drafts is 1 + penalty[k-1] * scale, for positions up to 2048.
    // Fit time = a + b * penalty. Only populated widths can identify the slope.
    double sw = 0, sx = 0, sy = 0, sxx = 0, sxy = 0;
    std::size_t support = 0;
    struct Point { double weight, x, y; };
    std::vector<Point> used;
    for (std::size_t k = 1; k < bins.size(); ++k) {
        const auto& times = bins[k].slow;
        if (times.size() < 12) continue;
        ++support;
        const double w = static_cast<double>(std::min<std::size_t>(times.size(), 80));
        const double x = penalty.at(k - 1), y = midpoint(times);
        used.push_back({w, x, y});
        sw += w; sx += w * x; sy += w * y;
        sxx += w * x * x; sxy += w * x * y;
    }
    const double denom = sw * sxx - sx * sx;
    if (support < 3 || !(denom > 0)) throw std::runtime_error("insufficient width coverage");
    const double b = (sw * sxy - sx * sy) / denom;
    const double a = (sy - b * sx) / sw;
    if (!(a > 0)) throw std::runtime_error("invalid intercept");
    double ss = 0;
    for (const auto& p : used) {
        const auto diff = p.y - (a + b * p.x);
        ss += p.weight * diff * diff;
    }
    return {a, b / a, std::sqrt(ss / sw)};
}

void summarize(const Grid& bins) {
    std::size_t total = 0, tokens = 0;
    std::cout << std::fixed << std::setprecision(3);
    std::cout << "drafts cycles emitted rank0_ms rank1_ms slower_ms\n";
    for (std::size_t k = 0; k < bins.size(); ++k) {
        const auto& v = bins[k];
        if (v.slow.empty()) continue;
        total += v.slow.size(); tokens += v.emitted;
        std::cout << k << ' ' << v.slow.size() << ' ' << v.emitted << ' '
                  << midpoint(v.first) << ' ' << midpoint(v.second) << ' '
                  << midpoint(v.slow) << '\n';
    }
    std::cout << "cycles " << total << " emitted " << tokens << '\n';
    const auto fit = estimate(bins);
    std::cout << "intercept_ms " << fit.base << " scale " << fit.scale
              << " weighted_rms_ms " << fit.rms << " suggested_percent "
              << std::lround(100. * std::clamp(fit.scale, .30, 2.50)) << '\n';
}

void tests() {
    std::ostringstream good;
    for (std::size_t k = 0; k < penalty.size(); ++k) {
        const auto time = std::lround(50000. * (1. + 1.5 * penalty[k]));
        for (int j = 0; j < 20; ++j)
            good << k + 2 << " 1 " << time << ' ' << time - 100 << '\n';
    }
    std::istringstream input(good.str());
    auto bins = read(input);
    bins[1].add(1, 2000000, 1000000); // isolated long sample
    const auto fit = estimate(bins);
    if (std::abs(fit.base - 50.) > 1e-8 || std::abs(fit.scale - 1.5) > 1e-8 ||
        fit.rms > 1e-8 || midpoint({4000, 1000, 2000, 9000})!=3.)
        throw std::runtime_error("fit check");
    for (auto line : {"0 1 4 4", "9 1 4 4", "2 3 4 4", "2 -1 4 4", "2 1 -2 4",
                      "3 2 4 0", "7 1 1 2500001", "3 2 12", "2 2 11 12 extra"}) {
        std::istringstream bad(line);
        try { (void)read(bad); }
        catch (const std::runtime_error&) { continue; }
        throw std::runtime_error("accepted a malformed row");
    }
    std::ostringstream session;
    session << "7 1 101010 100000\n";
    for (int i = 0; i < 10; ++i) {
        session << "7 8 100000 101010\n";
        for (int j = 0; j < 38; ++j) session << "8 8 91000 90000\n";
        session << "7 7 85000 86000\n1 1 70000 71000\n";
    }
    std::istringstream pass(session.str()), partial("7 1 12 13\n"), extra(session.str() + "1 1 1 2\n"),
                       middle("7 1 1 1\n7 8 1 2\n7 8 1 2\n");
    auto result = read(pass, true);
    if (result[0].slow.size() || result[6].slow.size() != 10 || result[7].slow.size() != 380)
        throw std::runtime_error("session window");
    for (auto* bad : {&partial, &extra, &middle}) {
        try { (void)read(*bad, true); }
        catch (const std::runtime_error&) { continue; }
        throw std::runtime_error("invalid session");
    }
    try { (void)estimate(Grid{}); }
    catch (const std::runtime_error&) { return; }
    throw std::runtime_error("accepted an empty trace");
}
} // namespace

int main(int argc, char** argv) {
    try {
        std::locale::global(std::locale::classic());
        if (argc == 2 && std::string_view(argv[1]) == "--check") {
            tests();
            return 0;
        }
        const bool session = argc == 2 && std::string_view(argv[1]) == "--session";
        if (!session && argc != 1) throw std::runtime_error("usage: cycle27 [--check|--session]");
        summarize(read(std::cin, session));
        return 0;
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
