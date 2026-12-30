// Bowed-string digital waveguide (after the STK "Bowed" model). No samples.
// Simplifications: one string per note, one polarisation, static bow settings, 3-mode body.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <vector>
namespace wspo {
constexpr double PI = 3.14159265358979323846;
struct Delay {                       // fractional delay, linear interpolation
    std::vector<float> b = std::vector<float>(4096, 0.f); int w = 0;
    float read(double d) const {
        double r = w - d; while (r < 0) r += 4096;
        int i = (int)r; float f = (float)(r - i);
        return b[i & 4095] * (1 - f) + b[(i + 1) & 4095] * f;
    }
    void write(float x) { b[w] = x; w = (w + 1) & 4095; }
};
struct Mode {                        // band-pass body resonance
    double b0, a1, a2, x1 = 0, x2 = 0, y1 = 0, y2 = 0;
    Mode(double f, double q, double sr) {
        double o = 2 * PI * f / sr, al = std::sin(o) / (2 * q), a0 = 1 + al;
        b0 = al / a0; a1 = -2 * std::cos(o) / a0; a2 = (1 - al) / a0;
    }
    double run(double x) {
        double y = b0 * (x - x2) - a1 * y1 - a2 * y2;
        x2 = x1; x1 = x; y2 = y1; y1 = y; return y;
    }
};
inline double midiHz(int m) { return 440.0 * std::pow(2.0, (m - 69) / 12.0); }

// Adds one note into out. Each note is its own voice.
inline void note(std::vector<float>& out, int sr, int midi, size_t start, size_t len, int vel) {
    Delay neck, bridge; Mode m1(280, 8, sr), m2(530, 7, sr), m3(2500, 2.5, sr);
    double f = midiHz(midi), p = 0.75 - 0.2 * 22050.0 / sr, o = 2 * PI * f / sr;
    double loop = sr / f - std::atan2(p * std::sin(o), 1 - p * std::cos(o)) / o;
    double lp = 0, beta = 0.18, v = 0.03 + 0.2 * vel / 127.0;
    size_t att = sr / 25, rel = sr / 6, total = len + sr / 2;
    for (size_t n = 0; n < total && start + n < out.size(); ++n) {
        double env = std::min(1.0, (double)n / att);
        if (n > len) env *= std::max(0.0, 1.0 - double(n - len) / rel);
        double vib = 1 + 0.004 * std::min(1.0, n / (0.4 * sr)) * std::sin(2 * PI * 5.5 * n / sr);
        double fromBridge = bridge.read(loop * vib * beta);
        lp = (1 - p) * 0.95 * fromBridge + p * lp;
        double br = -lp, nut = -neck.read(loop * vib * (1 - beta));
        double dv = v * env - (br + nut);
        double friction = std::min(1.0, std::pow(std::fabs(dv * 1.5) + 0.75, -4.0));
        double add = env > 0 ? dv * friction : 0.0;
        neck.write(float(br + add)); bridge.write(float(nut + add));
        double s = 0.4 * fromBridge + m1.run(fromBridge) + m2.run(fromBridge) + 0.8 * m3.run(fromBridge);
        double fade = std::min(1.0, double(total - n) / att);
        out[start + n] += float(s * 0.6 * fade);
    }
}

// notes: {midi, startStep, lengthSteps, velocity}*, one step = a 16th note.
// Returns a complete 16-bit stereo WAV.
inline std::vector<uint8_t> renderWav(const int* n, int count, int bpm, int sr) {
    auto at = [&](long long step) { return size_t(step * sr * 15 / bpm); };
    size_t end = 0;
    for (int i = 0; i + 3 < count; i += 4) end = std::max(end, at(n[i + 1] + n[i + 2]));
    std::vector<float> mix(end + sr, 0.f);
    for (int i = 0; i + 3 < count; i += 4)
        note(mix, sr, n[i], at(n[i + 1]), at(n[i + 2]), n[i + 3]);
    uint32_t data = uint32_t(mix.size() * 4);
    std::vector<uint8_t> w(44 + data);
    auto str = [&](int o, const char* s) { std::memcpy(&w[o], s, 4); };
    auto le = [&](size_t o, uint32_t v, int bytes) { for (int i = 0; i < bytes; ++i) w[o + i] = (v >> (8 * i)) & 255; };
    str(0, "RIFF"); le(4, 36 + data, 4); str(8, "WAVE"); str(12, "fmt "); le(16, 16, 4);
    le(20, 1, 2); le(22, 2, 2); le(24, sr, 4); le(28, sr * 4, 4); le(32, 4, 2); le(34, 16, 2);
    str(36, "data"); le(40, data, 4);
    for (size_t i = 0; i < mix.size(); ++i) {
        float x = std::isfinite(mix[i]) ? std::clamp(mix[i], -1.f, 1.f) : 0.f;
        uint16_t s = uint16_t(int16_t(x * 32767));
        le(44 + i * 4, s, 2); le(46 + i * 4, s, 2);
    }
    return w;
}
}
