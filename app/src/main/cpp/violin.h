// Bowed/plucked string waveguide with per-articulation behaviour. No samples.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <vector>
namespace wspo {
constexpr double PI = 3.14159265358979323846;
struct Delay {
    std::vector<float> b = std::vector<float>(4096, 0.f); int w = 0;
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

enum Art { SUSTAIN, LEGATO, VIBRATO, STACCATO, SPICCATO, DETACHE, MARCATO, PIZZICATO,
           SORDINO, TREMOLO, TRILL, RUNS, COLLEGNO, PONTICELLO, TASTO, SMART };
struct Style { double att, rel, hold, accent, vib, beta, press, bright, noise, ring; };
const Style STYLE[15] = {
    {.07,.12,1,0,.6,0,1,1,1,.95},      {.05,.1,1,0,.8,0,1,1,.8,.95},
    {.09,.14,1,0,2,0,1,1,1,.95},       {.012,.04,.42,.5,0,0,1.15,1.1,1.5,.97},
    {.004,.02,.16,.9,0,0,1,1.2,3,.99}, {.025,.06,.85,.25,.4,0,1,1,1.2,.95},
    {.008,.08,.75,1,.9,0,1.3,1.15,2,.95}, {.001,.02,0,0,0,0,1,.7,0,.994},
    {.1,.16,1,0,.7,0,.9,.22,.6,.95},   {.03,.08,1,.2,0,0,1.1,1,2.5,.95},
    {.04,.08,1,0,0,0,1,1,1,.95},       {.008,.03,.95,.15,0,0,1.05,1.05,1,.95},
    {.001,.02,0,0,0,0,1,1.2,0,.96},    {.06,.1,1,0,.5,.07,1.35,2,3,.95},
    {.09,.14,1,0,.7,.28,.75,.3,.6,.95}};

struct N { int midi, start, len, vel, art, pan, track; };

// Smart picks from length, velocity, tempo and whether neighbours connect.
inline void resolve(std::vector<N>& v, int bpm) {
    const std::vector<N> src = v;
    for (auto& n : v) {
        if (n.art < 0 || n.art > SMART) n.art = SUSTAIN;
        if (n.art != SMART) continue;
        bool before = false, after = false;
        for (auto& o : src) if (o.track == n.track) {
            if (o.start < n.start && o.start + o.len >= n.start) before = true;
            if (o.start > n.start && o.start <= n.start + n.len) after = true;
        }
        if (n.len <= 1 && (before || after)) n.art = bpm >= 90 ? RUNS : DETACHE;
        else if (n.len <= 2 && !after) n.art = n.vel >= 105 ? SPICCATO : STACCATO;
        else if (n.vel >= 112) n.art = MARCATO;
        else if (before) n.art = LEGATO;
        else n.art = n.len >= 8 ? VIBRATO : DETACHE;
    }
}

// One string playing one note, or a slurred chain of notes, into a stereo buffer.
inline void phrase(std::vector<float>& out, int sr, const std::vector<N>& p, int bpm, const float* k) {
    auto at = [&](int step) { return size_t((long long)step * sr * 15 / bpm); };
    size_t begin = at(p[0].start), total = at(p.back().start + p.back().len) + sr * 6 / 10;
    Delay neck, bridge;
    Mode body[] = {{280,8,1,(double)sr}, {460,10,.6,(double)sr}, {550,8,.8,(double)sr},
                   {1100,5,.35,(double)sr}, {2500,2.5,.8,(double)sr}, {3600,4,.3,(double)sr}};
    double pole = 0.75 - 0.2 * 22050.0 / sr, lp = 0, tone = 0, low = 0, loop = 0, phase = 0, rough = 0;
    double pan = p[0].pan;
    uint32_t seed = uint32_t(p[0].midi * 7919 + p[0].start * 31 + 1);
    size_t i = 0;
    for (size_t t = begin; t < total && 2 * t + 1 < out.size(); ++t) {
        while (i + 1 < p.size() && t >= at(p[i + 1].start)) ++i;
        const N& n = p[i]; const Style& s = STYLE[n.art];
        double since = double(t - at(n.start)) / sr, age = double(t - begin) / sr;
        double dur = double(at(n.start + n.len) - at(n.start)) / sr;
        bool pluck = n.art == PIZZICATO || n.art == COLLEGNO, last = i + 1 == p.size();
        seed = seed * 1664525u + 1013904223u;
        double noise = double(seed >> 8) / 8388608.0 - 1.0;
        rough += 0.25 * (noise - rough);

        int midi = n.midi + (n.art == TRILL && std::fmod(since * 7.5, 1.0) > 0.5 ? 2 : 0);
        double f = midiHz(midi), o = 2 * PI * f / sr;
        double target = sr / f - std::atan2(pole * std::sin(o), 1 - pole * std::cos(o)) / o;
        double glide = n.art == TRILL || n.art == RUNS ? 0.004 : 0.004 + 0.05 * k[7];
        loop = loop == 0 ? target : loop + (target - loop) * (1 - std::exp(-1.0 / (sr * glide)));
        phase += 2 * PI * (4 + 3 * k[3]) / sr;
        double onset = std::clamp((age - 0.15) / 0.35, 0.0, 1.0);
        double wobble = 1 + 0.012 * k[2] * s.vib * onset * std::sin(phase);

        double bowTime = last ? dur * s.hold : dur;
        bool lifted = last && since > bowTime;
        double env = std::min(1.0, age / STYLE[p[0].art].att);
        if (lifted) env *= std::max(0.0, 1 - (since - bowTime) / s.rel);
        if (n.art == TREMOLO) env *= 0.3 + 0.7 * std::fabs(std::sin(PI * 13 * since));
        double accent = 1 + s.accent * std::exp(-since / 0.045);
        double swell = dur > 0.8 ? 1 + 0.15 * std::sin(PI * std::min(1.0, since / dur)) : 1;
        double speed = (0.03 + 0.2 * n.vel / 127.0 * (0.3 + 0.7 * k[0]))
                       * env * accent * swell * (1 + 0.12 * s.noise * rough);

        double hit = 0;
        if (n.art == PIZZICATO && since * sr < loop) hit = (rough + 0.3 * noise) * 0.6 * n.vel / 127.0;
        if (n.art == COLLEGNO && since < 0.004) hit = noise * 0.4 * n.vel / 127.0;

        double beta = s.beta > 0 ? s.beta : 0.1 + 0.16 * k[5];
        double fromBridge = bridge.read(loop * wobble * beta);
        lp = (1 - pole) * (pluck || lifted ? s.ring : 0.95) * fromBridge + pole * lp;
        double br = -lp, nut = -neck.read(loop * wobble * (1 - beta)), add = 0;
        if (!pluck && env > 0) {
            double dv = speed - (br + nut), slope = 1.5 * (1.5 - k[4]) / s.press;
            add = dv * std::min(1.0, std::pow(std::fabs(dv * slope) + 0.75, -4.0));
        }
        neck.write(float(br + add + hit)); bridge.write(float(nut + add + hit));

        double y = 0.35 * fromBridge;
        for (auto& m : body) y += m.run(fromBridge);
        double a = std::exp(-2 * PI * std::min((1500 + 9000 * k[6]) * s.bright, 18000.0) / sr);
        tone = (1 - a) * y + a * tone;
        low += 0.11 * (tone - low);
        y = n.art == PONTICELLO ? 1.6 * (tone - 0.7 * low) : tone;
        y *= 0.6 * (0.2 + 0.8 * k[1]) * (pluck ? 1.4 : 1.0);
        y *= std::min(1.0, double(total - t) / (0.03 * sr));
        pan += (n.pan - pan) * 0.002;
        double angle = std::clamp(pan / 128.0, 0.0, 1.0) * PI / 2;
        out[2 * t] += float(y * std::cos(angle) * 1.414);
        out[2 * t + 1] += float(y * std::sin(angle) * 1.414);
    }
}

inline void room(std::vector<float>& m, float amount) {
    const int lengths[] = {1557, 1617, 1491, 1422};
    size_t frames = m.size() / 2;
    for (int ch = 0; ch < 2; ++ch) {
        std::vector<float> wet(frames, 0.f);
        for (int len : lengths) {
            std::vector<float> line(len + ch * 23, 0.f); size_t w = 0; float damp = 0;
            for (size_t i = 0; i < frames; ++i) {
                float o = line[w]; damp = o * 0.6f + damp * 0.4f;
                line[w] = m[2 * i + ch] + damp * 0.78f; wet[i] += o; w = (w + 1) % line.size();
            }
        }
        for (size_t i = 0; i < frames; ++i) m[2 * i + ch] += wet[i] * amount * 0.12f;
    }
}

// data: {midi, startStep, lengthSteps, velocity, articulation, pan, track}*
// k: dynamics, expression, vibrato depth, vibrato speed, pressure, position, brightness, glide, room
inline std::vector<uint8_t> renderWav(const int* d, int count, int bpm, int sr, const float* k) {
    std::vector<N> notes;
    for (int i = 0; i + 6 < count; i += 7)
        notes.push_back({d[i], d[i+1], d[i+2], d[i+3], d[i+4], d[i+5], d[i+6]});
    std::stable_sort(notes.begin(), notes.end(), [](const N& a, const N& b) { return a.start < b.start; });
    resolve(notes, bpm);
    std::vector<std::vector<N>> phrases;
    int end = 0;
    for (auto& n : notes) {
        end = std::max(end, n.start + n.len);
        bool joined = false;
        if (n.art == LEGATO || n.art == RUNS) for (auto& p : phrases) {
            N& l = p.back();
            if (l.track == n.track && l.start < n.start && l.start + l.len >= n.start
                && l.art != PIZZICATO && l.art != COLLEGNO) {
                l.len = n.start - l.start; p.push_back(n); joined = true; break;
            }
        }
        if (!joined) phrases.push_back({n});
    }
    size_t frames = size_t((long long)end * sr * 15 / bpm) + sr;
    std::vector<float> mix(frames * 2, 0.f);
    for (auto& p : phrases) phrase(mix, sr, p, bpm, k);
    room(mix, k[8]);
    uint32_t data = uint32_t(frames * 4);
    std::vector<uint8_t> w(44 + data);
    auto str = [&](int o, const char* s) { std::memcpy(&w[o], s, 4); };
    auto le = [&](size_t o, uint32_t v, int bytes) { for (int i = 0; i < bytes; ++i) w[o + i] = (v >> (8 * i)) & 255; };
    str(0, "RIFF"); le(4, 36 + data, 4); str(8, "WAVE"); str(12, "fmt "); le(16, 16, 4);
    le(20, 1, 2); le(22, 2, 2); le(24, sr, 4); le(28, sr * 4, 4); le(32, 4, 2); le(34, 16, 2);
    str(36, "data"); le(40, data, 4);
    for (size_t i = 0; i < mix.size(); ++i) {
        float x = std::isfinite(mix[i]) ? std::clamp(mix[i], -1.f, 1.f) : 0.f;
        le(44 + i * 2, uint16_t(int16_t(x * 32767)), 2);
    }
    return w;
}
}
