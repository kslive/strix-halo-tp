// SPDX-License-Identifier: MIT
#include "strix_dflash.hpp"
#include <cmath>
#include <cstdio>
#include <limits>
#include <stdexcept>
using namespace strix_dflash;
void check(bool ok) {
    if (!ok) throw std::runtime_error("DFlash price invariant");
}
int main() {
    check(!parse(nullptr));
    for (auto v : {"", "0", "1", "12x", "00", "41 ", "-1", "14", "51"})
        check(!parse(v));
    std::array<double, 7> q{};
    auto read = [&](int i) { return q.at(i); };
    Costs a{0.12, {14.5, 15.8, 17.1, 18.1, 19.8, 21.3, 22.8, 24.7}};
    unsigned tests = 0;
    for (unsigned f = 1; f <= 4; ++f)
        for (unsigned mode = 1; mode <= 3; ++mode) {
            const char name[] = {char('0' + f), char('0' + mode), 0};
            Policy p = parse(name);
            check(p && p.mode == mode && p.family == f);
            auto select = [&](int n) { return choose(p, a, n, -1, 0.14, 0, read); };
            check(select(0) == -1 && select(8) == -1);
            q.fill(1);
            check(select(7) == 7);
            q[4] = std::numeric_limits<double>::quiet_NaN();
            check(select(5) == -1 && select(4) == 4);
            q.fill(0);
            check(select(7) == 0);
            check(choose(p, a, 1, -1, 0.14, 8193, read) == -1);
            auto b = a;
            b.cycle_ms[6] = 0;
            check(choose(p, b, 7, -1, 0.14, 0, read) == -1);
        }
    // Compute the expectation again by summing mutually exclusive outcomes.
    for (unsigned mode = 1; mode <= 3; ++mode)
        for (unsigned ctx : {0u, 1024u, 8192u})
            for (double ema : {0.01, 0.09, 0.12, 0.25})
                for (int n = 1; n <= 7; ++n)
                    for (int seed = 0; seed < 2187; ++seed) {
                        int t = seed;
                        for (double& v : q) { v = (t % 3) * .412 + .137; t /= 3; }
                        const int got = choose({1, mode}, a, n, -1, ema, ctx, read);
                        double high = -1.e10;
                        int pos = -1;
                        for (int width = 0; width <= n; ++width) {
                            double mean = 0;
                            for (int k = 0; k <= width; ++k) {
                                double pr = k == width ? 1 : (1 - q[k]);
                                for (int j = 0; j < k; ++j) pr *= q[j];
                                mean += (k + 1) * pr;
                            }
                            const double ms = a.cycle_ms[width] + (5 + width) * ctx / 204800.;
                            const double price = mode == 2 ?
                                0.5 * (a.rate + std::clamp(ema, a.rate / 2, a.rate * 1.5)) : a.rate;
                            const double v = mode == 3 ? mean / ms : mean - price * ms;
                            if (v > high) { high = v; pos = width; }
                        }
                        check(got == pos);
                        ++tests;
                    }
    std::printf("DFlash widths checked %u\n", tests);
}
