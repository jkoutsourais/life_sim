#pragma once
#include <algorithm>
#include <cmath>
#include <vector>

// Middle value; robust to the occasional slow tick a shared CI machine throws in.
inline double median(std::vector<double> values) {
    if (values.empty()) return 0.0;
    std::sort(values.begin(), values.end());
    const size_t mid = values.size() / 2;
    return values.size() % 2 ? values[mid] : 0.5 * (values[mid - 1] + values[mid]);
}

// Growth exponent k in t ≈ c·N^k: least-squares slope of log t against log N.
// A constant factor (faster/slower machine) only shifts c, never k.
// Points with t <= 0 are skipped; fewer than two usable points -> 0.
inline double fit_exponent(const std::vector<double>& n, const std::vector<double>& t) {
    std::vector<double> lx, ly;
    for (size_t i = 0; i < n.size() && i < t.size(); ++i) {
        if (n[i] > 0.0 && t[i] > 0.0) {
            lx.push_back(std::log(n[i]));
            ly.push_back(std::log(t[i]));
        }
    }
    if (lx.size() < 2) return 0.0;

    double mx = 0.0, my = 0.0;
    for (size_t i = 0; i < lx.size(); ++i) { mx += lx[i]; my += ly[i]; }
    mx /= lx.size();
    my /= ly.size();

    double cov = 0.0, var = 0.0;
    for (size_t i = 0; i < lx.size(); ++i) {
        cov += (lx[i] - mx) * (ly[i] - my);
        var += (lx[i] - mx) * (lx[i] - mx);
    }
    return var > 0.0 ? cov / var : 0.0;
}
