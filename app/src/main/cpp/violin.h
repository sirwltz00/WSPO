// Bowed/plucked string waveguide with per-articulation behaviour. No samples.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <utility>
#include <vector>
#include "reverb.h"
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

constexpr double BODY_GAIN = 0.4;
struct N { int midi, start, len, vel, art, pan, track; const float* bend = nullptr; int points = 0; int id = 0; };

// Smart picks from length, velocity, tempo and whether neighbours connect.
inline void resolve(std::vector<N>& v, int bpm) {
    const std::vector<N> src = v;
    for (auto& n : v) {
        if (n.art < 0 || n.art > SMART) n.art = SMART;   // unassigned notes are Smart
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

struct Noise {
    uint32_t s;
    double operator()() { s = s * 1664525u + 1013904223u; return double(s >> 8) / 8388608.0 - 1.0; }
};
// Deterministic "player" intonation as (position 0..1, cents) points: approach, drift and vibrato.
inline std::vector<float> autoBend(int midi, int start, int len, int art, int bpm, float depth, float rate) {
    if (art == PIZZICATO || art == COLLEGNO) return {0, 0, 1, 0};
    double secs = len * 15.0 / bpm, sec = 0.17, sign = 1, drift = 0;
    Noise r{uint32_t(midi * 1009 + start * 7919 + 17)}; r(); r();
    std::vector<float> p = {0.f, art == LEGATO || art == RUNS ? -2.f : float(-9 + 5 * r())};
    auto add = [&](double at, double cents) {
        double t = at / secs;
        if (t > p[p.size() - 2] + 0.005 && t < 0.97) { p.push_back(float(t)); p.push_back(float(cents)); }
    };
    add(0.09, 2.5 * r());
    double amp = 55 * depth * (art >= 0 && art < SMART ? STYLE[art].vib : 0.6);
    bool vib = amp > 0.5 && secs > 0.35;
    while (sec < secs - 0.05) {
        drift = 0.7 * drift + 2.5 * r();
        double grow = std::clamp((sec - 0.12) / 0.45, 0.0, 1.0);
        add(sec, drift + (vib ? amp * grow * (sign * (1 + 0.15 * r()) - 0.12) : 0));
        sec += vib ? 0.5 / (4.6 + 2.4 * rate) * (1 + 0.08 * r()) : 0.22;
        sign = -sign;
    }
    p.push_back(1.f); p.push_back(float(drift * 0.5));
    return p;
}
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
struct String {
    Delay neck, bridge; double lp = 0;
    double run(double loop, double beta, double pole, double gain, double bow, double slope, bool bowing,
               double noise, double hit) {
        double in = bridge.read(loop * beta);
        lp = (1 - pole) * gain * in + pole * lp;
        double br = -lp, nut = -neck.read(loop * (1 - beta)), add = 0;
        if (bowing) {
            double dv = bow - (br + nut);
            double grip = std::min(1.0, std::pow(std::fabs(dv * slope) + 0.75, -4.0));
            add = dv * grip * (1 + 0.2 * noise) + noise * (1 - grip) * bow * 0.1;   // rosin hiss while slipping
        }
        neck.write(float(br + add + hit)); bridge.write(float(nut + add + hit));
        return in;
    }
};

// One bowed line: a single note, or a slurred chain that shares bow, vibrato and string.
inline void phrase(std::vector<float>& out, int sr, const std::vector<N>& p, int bpm, const float* k,
                   const int* curve, int curveCount) {
    auto at = [&](int step) { return size_t((long long)step * sr * 15 / bpm); };
    size_t begin = at(p[0].start), total = at(p.back().start + p.back().len) + sr * 6 / 10, i = 0;
    String strings[2]; int live = 0;
    Noise noise{uint32_t(p[0].midi * 7919 + p[0].start * 31 + 1)};
    double mid = p[0].midi, pitch = mid, level = -1, tone = 0, low = 0, hiss = 0, drift = 0,
           loop = 0, ringLoop = 0, pan = p[0].pan;
    bool ringing = false;
    std::vector<std::vector<float>> curves;
    for (auto& n : p) curves.push_back(n.points ? std::vector<float>(n.bend, n.bend + 2 * n.points)
        : autoBend(n.midi, n.start, n.len, n.art, bpm, k[2], k[3]));
    std::vector<std::pair<size_t, int>> expr;   // this track's Expression lane
    for (int c = 0; c + 2 < curveCount; c += 3) if (curve[c] == p[0].track) expr.push_back({at(curve[c+1]), curve[c+2]});
    size_t e = 0;
    double cents = curves[0][1], bend = cents, express = expr.empty() ? 1.0 : expr[0].second / 96.0;
    for (size_t t = begin; t < total && 2 * t + 1 < out.size(); ++t) {
        while (i + 1 < p.size() && t >= at(p[i + 1].start)) {
            int jump = std::abs(p[i + 1].midi - p[i].midi);
            ++i;
            if (jump > 5 && k[7] < 0.7f) {   // string crossing: the old string rings while the bow moves over
                ringLoop = loop; ringing = true; live ^= 1; strings[live] = String();
                mid = pitch = p[i].midi;
            }
        }
        const N& n = p[i]; const Style& s = STYLE[n.art];
        double since = double(t - at(n.start)) / sr, age = double(t - begin) / sr;
        double dur = double(at(n.start + n.len) - at(n.start)) / sr;
        bool pluck = n.art == PIZZICATO || n.art == COLLEGNO, last = i + 1 == p.size(), slurred = i > 0;
        double white = noise();
        hiss += 0.35 * (white - hiss);
        drift += 0.0006 * (noise() - drift);

        double goal = n.midi + (n.art == TRILL && std::fmod(since * 7.5, 1.0) > 0.5 ? 2 : 0);
        double glide = n.art == TRILL || n.art == RUNS ? 0.004 : 0.0025 + 0.12 * k[7] * k[7] * k[7];
        double a = 1 - std::exp(-1.0 / (sr * glide));
        mid += (goal - mid) * a; pitch += (mid - pitch) * a;
        double length = dur > 0 ? dur : 1;
        if ((t & 31) == 0) cents = curveAt(curves[i].data(), int(curves[i].size() / 2), std::min(1.0, since / length));
        bend += (cents - bend) * 0.004;
        double f = 440.0 * std::pow(2.0, (pitch + bend / 100 - 69) / 12.0);
        while (e + 1 < expr.size() && expr[e + 1].first <= t) ++e;
        double x = expr.empty() ? 96 : expr[e].second;
        if (e + 1 < expr.size() && t > expr[e].first)
            x += (expr[e+1].second - x) * double(t - expr[e].first) / double(expr[e+1].first - expr[e].first);
        express += (x / 96.0 - express) * 0.002;
        double want = n.vel / 127.0 * (0.3 + 0.7 * k[0]) * express;
        level = level < 0 ? want : level + (want - level) * (1 - std::exp(-1.0 / (sr * 0.06)));
        bool lifted = last && since > (n.art == SPICCATO ? 0.075 : dur * s.hold);
        double env = std::min(1.0, age / STYLE[p[0].art].att);
        env = env * env * (3 - 2 * env);
        if (lifted) env *= std::max(0.0, 1 - (since - dur * s.hold) / s.rel);
        if (n.art == SPICCATO) env = since < 0.075 ? std::sin(PI * since / 0.075) : 0;   // one bounce
        double accent = 1 + s.accent * std::exp(-since / 0.045);
        double swell = dur > 0.6 ? 1 + 0.18 * std::sin(PI * std::min(1.0, since / dur)) : 1;
        double change = (since - 0.012) / 0.016;
        double dip = slurred ? 1 - 0.22 * std::exp(-change * change) : 1;   // finger change
        double speed = (0.03 + 0.17 * level) * env * accent * swell * dip * (1 + 3 * drift);
        if (n.art == TREMOLO) speed *= std::tanh(3 * std::sin(2 * PI * 6.5 * since + 0.4));   // real bow reversals
        double slope = 1.5 * (1.5 - k[4]) / s.press * (1.15 - 0.3 * level)
                       / (1 + 0.7 * s.accent * std::exp(-since / 0.03));   // bite of extra pressure
        double bite = slurred ? 1.5 * std::exp(-since / 0.01) : 5 * (0.5 + s.accent) * std::exp(-age / 0.035);

        double pole = std::clamp(0.52 - 0.2 * k[6] - 0.2 * level + (n.midi < 62 ? 0.07 : n.midi < 69 ? 0.03 : n.midi < 76 ? 0.0 : -0.03), 0.14, 0.7);
        double o = 2 * PI * f / sr;
        loop = sr / f - std::atan2(pole * std::sin(o), 1 - pole * std::cos(o)) / o;
        double hit = 0;
        if (n.art == PIZZICATO && since * sr < loop) hit = (hiss + 0.3 * white) * 0.6 * n.vel / 127.0;
        if (n.art == COLLEGNO && since < 0.004) hit = white * 0.4 * n.vel / 127.0;
        double beta = s.beta > 0 ? s.beta : 0.1 + 0.16 * k[5];
        double y = strings[live].run(loop, beta, pole, pluck || lifted ? s.ring : 0.97, speed, slope,
                                     !pluck && env > 0, hiss * s.noise * (1 + bite), hit);
        if (ringing) y += strings[1 - live].run(ringLoop, beta, pole, 0.975, 0, 1, false, 0, 0);

        double cut = std::min((5000 + 11000 * k[6] * (0.4 + level)) * s.bright, 18000.0);
        double c = std::exp(-2 * PI * cut / sr);
        tone = (1 - c) * y + c * tone;
        low += 0.11 * (tone - low);
        y = n.art == PONTICELLO ? 1.6 * (tone - 0.7 * low) : tone;
        if (!pluck) y += (white - hiss) * speed * 0.035 * s.noise;   // bow "air"
        y *= (0.35 + 0.65 * express) * (0.2 + 0.8 * k[1]) * (pluck ? 1.4 : 1.0) * std::min(1.0, double(total - t) / (0.03 * sr));
        pan += (n.pan - pan) * 0.002;
        double angle = std::clamp(pan / 128.0, 0.0, 1.0) * PI / 2;
        out[2 * t] += float(y * std::cos(angle) * 1.414);
        out[2 * t + 1] += float(y * std::sin(angle) * 1.414);
    }
}

// Violin body: a direct path keeps full bandwidth; air, wood and bridge resonances colour it.
// The two channels differ slightly, like two microphones in front of one instrument.
inline void body(std::vector<float>& m, int sr) {
    double r = sr;
    for (int ch = 0; ch < 2; ++ch) {
        std::vector<Mode> modes = {{278,9,2.6,r}, {405,12,1,r}, {462,13,2,r}, {552,14,2,r}, {700,9,1.1,r}, {860,10,.8,r}};
        Noise random{12345}, side{uint32_t(99 + ch)};
        for (double f = 980; f < 12000; f *= 1.082) {
            double hill = std::log2(f / 2700) / 0.7, hollow = std::log2(f / 1350) / 0.25;
            double gain = (0.08 + 0.16 * std::exp(-hill * hill)) * (1 - 0.4 * std::exp(-hollow * hollow))
                          * (f > 6500 ? std::pow(6500 / f, 1.6) : 1.0) * std::pow(10.0, 0.22 * random());
            double sign = 1;
            double freq = f * (1 + 0.03 * random() + 0.007 * side()), q = 11 + 5 * random();
            modes.push_back(Mode(freq, q, sign * gain, r));
        }
        const double h = std::exp(-2 * PI * 170 / r);
        double before = 0, high = 0, warm = 0;
        const double presence = 1 - std::exp(-2 * PI * 3000 / r);
        for (size_t i = ch; i < m.size(); i += 2) {
            double x = m[i];
            high = h * (high + x - before); before = x;
            warm += presence * (x - warm);
            double y = 0.55 * high + 1.1 * (x - warm);
            for (auto& mode : modes) y += mode.run(x);
            m[i] = float(BODY_GAIN * y);
        }
    }
}

// Sorts, resolves Smart and chains slurred notes.
inline std::vector<std::vector<N>> group(std::vector<N>& notes, int bpm) {
    std::stable_sort(notes.begin(), notes.end(), [](const N& a, const N& b) { return a.start < b.start; });
    resolve(notes, bpm);
    std::vector<std::vector<N>> phrases;
    for (auto& n : notes) {
        bool joined = false;
        bool slur = n.art == LEGATO || n.art == RUNS, overlapSlur = n.art == SUSTAIN || n.art == VIBRATO;
        if (slur || overlapSlur) for (auto& p : phrases) {
            N& l = p.back();
            if (l.track == n.track && l.start < n.start && l.start + l.len >= n.start + (slur ? 0 : 1)
                && l.art != PIZZICATO && l.art != COLLEGNO) {
                l.len = n.start - l.start; p.push_back(n); joined = true; break;
            }
        }
        if (!joined) phrases.push_back({n});
    }
    return phrases;
}
// For each note, the index of the note it is slurred from, or -1.
inline std::vector<int> slurs(const int* d, int count, int bpm) {
    std::vector<N> notes;
    for (int i = 0; i + 6 < count; i += 7) {
        notes.push_back({d[i], d[i+1], d[i+2], d[i+3], d[i+4], d[i+5], d[i+6]});
        notes.back().id = i / 7;
    }
    size_t n = notes.size();
    std::vector<int> out(2 * n, -1);   // slur sources, then resolved articulations
    for (auto& p : group(notes, bpm)) for (size_t i = 1; i < p.size(); ++i) out[p[i].id] = p[i - 1].id;
    for (auto& m : notes) out[n + m.id] = m.art;
    return out;
}

// data: {midi, startStep, lengthSteps, velocity, articulation, pan, track}*
// k: dynamics, expression, vibrato depth, vibrato speed, pressure, position, brightness, glide, room
inline std::vector<uint8_t> renderWav(const int* d, int count, int bpm, int sr, const float* k,
                                      const float* bends = nullptr, const int* curve = nullptr, int curveCount = 0) {
    std::vector<N> notes;
    for (int i = 0; i + 6 < count; i += 7)
        {
        notes.push_back({d[i], d[i+1], d[i+2], d[i+3], d[i+4], d[i+5], d[i+6]});
        if (bends) { int c = int(*bends++); notes.back().bend = bends; notes.back().points = c; bends += 2 * c; }
    }
    std::vector<std::vector<N>> phrases = group(notes, bpm);
    int end = 0;
    for (auto& n : notes) end = std::max(end, n.start + n.len);
    int space = int(k[9]);
    size_t frames = size_t((long long)end * sr * 15 / bpm) + size_t(sr * (acoustics::space(space).rt60 * 0.8 + 0.7));
    std::vector<float> mix(frames * 2, 0.f);
    for (auto& p : phrases) phrase(mix, sr, p, bpm, k, curve, curveCount);
    body(mix, sr);
    acoustics::reverb(mix, sr, space, k[8]);
    for (float& v : mix) {   // soft limiter for dense passages
        float a = std::fabs(v);
        if (a > 0.8f) v = std::copysign(0.8f + 0.19f * std::tanh((a - 0.8f) / 0.19f), v);
    }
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
