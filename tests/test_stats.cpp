// Unit tests for the latency-statistics core. No framework: assert + a tiny runner, so the
// gate needs only a C++ compiler. Covers quantile correctness against known values, edge cases,
// and the reproducibility guarantee (same seed -> bit-identical bootstrap bounds).
#include "stats.hpp"

#include <cassert>
#include <cmath>
#include <cstdio>
#include <vector>

namespace {

bool close(double a, double b, double eps = 1e-9) { return std::fabs(a - b) <= eps; }

void test_quantile_known_values() {
    std::vector<double> xs;
    for (int i = 1; i <= 100; ++i) {
        xs.push_back(static_cast<double>(i));
    }
    // type-7: pos = (n-1)*q. n=100 -> median at pos 49.5 -> 50.5.
    assert(close(lat::quantile(xs, 0.5), 50.5));
    assert(close(lat::quantile(xs, 0.0), 1.0));
    assert(close(lat::quantile(xs, 1.0), 100.0));
    // p99: pos = 99*0.99 = 98.01 -> xs[98]=99 + 0.01*(100-99) = 99.01.
    assert(close(lat::quantile(xs, 0.99), 99.01));
}

void test_quantile_edges() {
    assert(close(lat::quantile({42.0}, 0.5), 42.0));
    assert(close(lat::quantile({42.0}, 0.0), 42.0));
    bool threw = false;
    try {
        lat::quantile({}, 0.5);
    } catch (const std::invalid_argument&) {
        threw = true;
    }
    assert(threw);
}

void test_quantile_unsorted_input_untouched() {
    std::vector<double> xs = {3.0, 1.0, 2.0};
    lat::quantile(xs, 0.5);
    assert(xs[0] == 3.0 && xs[1] == 1.0 && xs[2] == 2.0);  // caller's copy unsorted
}

void test_bootstrap_is_deterministic() {
    std::vector<double> xs;
    for (int i = 0; i < 500; ++i) {
        xs.push_back(static_cast<double>((i * 37) % 101));
    }
    lat::CI a = lat::bootstrap_quantile_ci(xs, 0.99, 1000, 12345);
    lat::CI b = lat::bootstrap_quantile_ci(xs, 0.99, 1000, 12345);
    assert(a.lo == b.lo && a.hi == b.hi);          // bit-identical, not merely close
    lat::CI c = lat::bootstrap_quantile_ci(xs, 0.99, 1000, 999);
    assert(a.lo != c.lo || a.hi != c.hi);          // a different seed moves the bounds
}

void test_bootstrap_brackets_point_estimate() {
    std::vector<double> xs;
    for (int i = 0; i < 1000; ++i) {
        xs.push_back(static_cast<double>(i));
    }
    const double p50 = lat::quantile(xs, 0.5);
    lat::CI ci = lat::bootstrap_quantile_ci(xs, 0.5, 2000, 7);
    assert(ci.lo <= p50 && p50 <= ci.hi);
    assert(ci.lo < ci.hi);
}

}  // namespace

int main() {
    test_quantile_known_values();
    test_quantile_edges();
    test_quantile_unsorted_input_untouched();
    test_bootstrap_is_deterministic();
    test_bootstrap_brackets_point_estimate();
    std::printf("all stats tests passed\n");
    return 0;
}
