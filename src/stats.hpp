// Bit-reproducible latency statistics: quantiles and bootstrap confidence intervals.
// Header-only so the harness and the unit tests share one definition. All randomness comes
// from a seeded splitmix64 PRNG (not std::random), so a given (data, seed) yields identical
// bootstrap bounds on every run and machine - a hard requirement for reproducible perf claims.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <stdexcept>
#include <vector>

namespace lat {

// Deterministic 64-bit PRNG. Same seed -> same stream, forever. No global state.
struct SplitMix64 {
    std::uint64_t state;
    explicit SplitMix64(std::uint64_t seed) : state(seed) {}
    std::uint64_t next() {
        std::uint64_t z = (state += 0x9E3779B97F4A7C15ULL);
        z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ULL;
        z = (z ^ (z >> 27)) * 0x94D049BB133111EBULL;
        return z ^ (z >> 31);
    }
    // Uniform index in [0, n) via Lemire's multiply-shift (no modulo bias for our sizes).
    std::size_t index(std::size_t n) {
        return static_cast<std::size_t>((static_cast<__uint128_t>(next()) * n) >> 64);
    }
};

// Type-7 (linear interpolation) quantile, matching numpy's default. q in [0, 1].
// Takes a copy so the caller's data is left unsorted; empty input is a usage error.
inline double quantile(std::vector<double> xs, double q) {
    if (xs.empty()) {
        throw std::invalid_argument("quantile of empty sample");
    }
    if (q < 0.0 || q > 1.0) {
        throw std::invalid_argument("quantile q out of [0,1]");
    }
    std::sort(xs.begin(), xs.end());
    if (xs.size() == 1) {
        return xs[0];
    }
    const double pos = q * static_cast<double>(xs.size() - 1);
    const double lo = std::floor(pos);
    const std::size_t i = static_cast<std::size_t>(lo);
    const double frac = pos - lo;
    if (i + 1 >= xs.size()) {
        return xs.back();
    }
    return xs[i] + frac * (xs[i + 1] - xs[i]);
}

struct CI {
    double lo;
    double hi;
};

// Percentile bootstrap CI for a quantile: resample-with-replacement B times, recompute the
// quantile of each resample, and take the alpha/2 and 1-alpha/2 quantiles of that bootstrap
// distribution. Deterministic given (xs, q, B, seed): the whole point is reproducible bounds.
inline CI bootstrap_quantile_ci(const std::vector<double>& xs, double q, int B,
                                std::uint64_t seed, double alpha = 0.05) {
    if (xs.empty()) {
        throw std::invalid_argument("bootstrap of empty sample");
    }
    if (B < 1) {
        throw std::invalid_argument("bootstrap needs B >= 1");
    }
    SplitMix64 rng(seed);
    std::vector<double> boot;
    boot.reserve(static_cast<std::size_t>(B));
    std::vector<double> resample(xs.size());
    for (int b = 0; b < B; ++b) {
        for (std::size_t k = 0; k < xs.size(); ++k) {
            resample[k] = xs[rng.index(xs.size())];
        }
        boot.push_back(quantile(resample, q));
    }
    return CI{quantile(boot, alpha / 2.0), quantile(boot, 1.0 - alpha / 2.0)};
}

}  // namespace lat
