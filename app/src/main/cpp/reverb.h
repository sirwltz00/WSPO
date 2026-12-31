// Shared stereo room for every instrument: early reflections plus an 8-line feedback delay network.
#pragma once
#include <algorithm>
#include <cmath>
#include <vector>
namespace acoustics {
struct Space { float rt60, preMs, wet, dampHz, size, early; };
inline Space space(int i) {   // Room, Concert Hall, Cathedral
    const Space s[3] = {{1.3f, 20, .25f, 7000, 1.0f, 1.0f}, {2.3f, 28, .32f, 5500, 1.7f, .7f},
                        {5.0f, 45, .38f, 3800, 2.6f, .45f}};
    return s[std::clamp(i, 0, 2)];
}
inline void reverb(std::vector<float>& m, int sr, int which, float amount) {
    Space p = space(which);
    float wet = p.wet * (0.6f + 0.8f * std::clamp(amount, 0.f, 1.f));   // never off
    const int base[8] = {1103, 1327, 1523, 1777, 1999, 2251, 2503, 2819};
    const int left[5] = {311, 677, 1091, 1553, 2203}, right[5] = {389, 743, 1201, 1709, 2377};
    std::vector<float> line[8], hist(32768, 0.f);
    size_t w[8] = {}; float lp[8] = {}, gain[8];
    for (int i = 0; i < 8; ++i) {
        int len = int(base[i] * p.size * sr / 48000);
        line[i].assign(len, 0.f);
        gain[i] = std::pow(10.f, -3.f * len / (sr * p.rt60));
    }
    size_t pre = size_t(sr * p.preMs / 1000);
    float a = std::exp(-6.2832f * p.dampHz / sr);
    for (size_t f = 0; f < m.size() / 2; ++f) {
        float dl = m[2 * f], dr = m[2 * f + 1], el = 0, er = 0;
        hist[f & 32767] = 0.5f * (dl + dr);
        for (int k = 0; k < 5; ++k) {
            float g = (0.42f - 0.06f * k) * (k & 1 ? -1.f : 1.f);
            el += g * hist[(f - pre - size_t(left[k] * p.size)) & 32767];
            er += g * hist[(f - pre - size_t(right[k] * p.size)) & 32767];
        }
        float in = 0.3f * hist[(f - pre) & 32767], v[8], sum = 0;
        for (int i = 0; i < 8; ++i) { v[i] = line[i][w[i]]; lp[i] = v[i] * (1 - a) + lp[i] * a; sum += lp[i]; }
        for (int i = 0; i < 8; ++i) {
            line[i][w[i]] = in + gain[i] * (lp[i] - 0.25f * sum);
            w[i] = (w[i] + 1) % line[i].size();
        }
        m[2 * f] = dl * (1 - 0.4f * wet) + wet * (p.early * el + 0.9f * (v[0] - v[2] + v[4] - v[6]));
        m[2 * f + 1] = dr * (1 - 0.4f * wet) + wet * (p.early * er + 0.9f * (v[1] - v[3] + v[5] - v[7]));
    }
}
}
