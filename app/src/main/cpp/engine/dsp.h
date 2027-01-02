// Instrument-independent building blocks: delay, resonators, noise, curves, limiter.
#pragma once
#include <array>
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <functional>
#include <utility>
#include <vector>
namespace wspo {
constexpr double PI = 3.14159265358979323846;
struct Delay {
    std::array<float, 4096> b{};  /* fixed size: notes never allocate */ int w = 0;
    float read(double d) const {
        double r = w - d; while (r < 0) r += 4096;
        int i = (int)r; float f = float(r - i);
        return b[i & 4095] * (1 - f) + b[(i + 1) & 4095] * f;
    }
    void write(float x) { b[w] = x; w = (w + 1) & 4095; }
};
struct Mode {
    double g, b0, a1, a2, x1 = 0, x2 = 0, y1 = 0, y2 = 0;
    Mode(double f, double q, double gain, double sr) : g(gain) {
        double o = 2 * PI * f / sr, al = std::sin(o) / (2 * q), a0 = 1 + al;
        b0 = al / a0; a1 = -2 * std::cos(o) / a0; a2 = (1 - al) / a0;
    }
    double run(double x) {
        double y = b0 * (x - x2) - a1 * y1 - a2 * y2;
        x2 = x1; x1 = x; y2 = y1; y1 = y; return g * y;
    }
};
inline double midiHz(int m) { return 440.0 * std::pow(2.0, (m - 69) / 12.0); }

struct Noise {
    uint32_t s;
    double operator()() { s = s * 1664525u + 1013904223u; return double(s >> 8) / 8388608.0 - 1.0; }
};
// Smooth, overshoot-free cubic through the points.
inline double curveAt(const float* p, int n, double t) {
    if (n < 1) return 0;
    if (t <= p[0]) return p[1];
    if (t >= p[2 * n - 2]) return p[2 * n - 1];
    int i = 0; while (i < n - 2 && p[2 * i + 2] < t) ++i;
    auto slope = [&](int j) -> double {
        if (j <= 0 || j >= n - 1) return 0;
        if ((p[2*j+1] - p[2*j-1]) * (p[2*j+3] - p[2*j+1]) <= 0) return 0;
        return (p[2*j+3] - p[2*j-1]) / std::max(1e-4f, p[2*j+2] - p[2*j-2]);
    };
    double h = std::max(1e-4f, p[2*i+2] - p[2*i]), u = (t - p[2*i]) / h, u2 = u * u, u3 = u2 * u;
    return (2*u3 - 3*u2 + 1) * p[2*i+1] + (u3 - 2*u2 + u) * h * slope(i)
         + (3*u2 - 2*u3) * p[2*i+3] + (u3 - u2) * h * slope(i + 1);
}
struct ViolinPeak {
    double b0, b1, b2, a1, a2;
    double x1 = 0, x2 = 0, y1 = 0, y2 = 0;
    ViolinPeak(double f, double db, double q, double sr) {
        double A = std::pow(10.0, db / 40.0);
        double w = 2.0 * PI * f / sr;
        double alpha = std::sin(w) / (2.0 * q);
        double a0 = 1.0 + alpha / A;
        b0 = (1.0 + alpha * A) / a0;
        b1 = (-2.0 * std::cos(w)) / a0;
        b2 = (1.0 - alpha * A) / a0;
        a1 = (-2.0 * std::cos(w)) / a0;
        a2 = (1.0 - alpha / A) / a0;
    }
    double run(double x) {
        double y = b0 * x + b1 * x1 + b2 * x2 - a1 * y1 - a2 * y2;
        x2 = x1; x1 = x; y2 = y1; y1 = y;
        return y;
    }
};

struct ViolinHighPass {
    double b0, b1, b2, a1, a2;
    double x1 = 0, x2 = 0, y1 = 0, y2 = 0;
    ViolinHighPass(double f, double q, double sr) {
        double w = 2.0 * PI * f / sr;
        double c = std::cos(w), alpha = std::sin(w) / (2.0 * q);
        double a0 = 1.0 + alpha;
        b0 = (0.5 * (1.0 + c)) / a0;
        b1 = (-(1.0 + c)) / a0;
        b2 = b0;
        a1 = (-2.0 * c) / a0;
        a2 = (1.0 - alpha) / a0;
    }
    double run(double x) {
        double y = b0 * x + b1 * x1 + b2 * x2 - a1 * y1 - a2 * y2;
        x2 = x1; x1 = x; y2 = y1; y1 = y;
        return y;
    }
};
inline void limit(std::vector<float>& m) {
    for (float& v : m) {
        float a = std::fabs(v);
        if (a > 0.8f) v = std::copysign(0.8f + 0.19f * std::tanh((a - 0.8f) / 0.19f), v);
    }
}
}
