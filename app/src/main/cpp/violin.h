// Bowed/plucked string waveguide with per-articulation behaviour. No samples.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <utility>
#include <functional>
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
    {.09,.14,1,0,1.3,0,1,1,1,.95},       {.012,.04,.42,.5,0,0,1.15,1.1,1.5,.97},
    {.004,.02,.16,.9,0,0,1,1.2,3,.99}, {.025,.06,.85,.25,.4,0,1,1,1.2,.95},
    {.008,.08,.75,1,.9,0,1.3,1.15,2,.95}, {.001,.02,0,0,0,0,1,.7,0,.994},
    {.1,.16,1,0,.7,0,.9,.22,.6,.95},   {.03,.08,1,.2,0,0,1.1,1,2.5,.95},
    {.04,.08,1,0,0,0,1,1,1,.95},       {.008,.03,.95,.15,0,0,1.05,1.05,1,.95},
    {.001,.02,0,0,0,0,1,1.2,0,.96},    {.06,.1,1,0,.5,.07,1.35,2,3,.95},
    {.09,.14,1,0,.7,.28,.75,.3,.6,.95}};

constexpr double BODY_GAIN = 0.68, FORCE_LO = 0.05, HIGH_EASE = 0.9;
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
        sec += vib ? 0.5 / (4.4 + 2.4 * rate) * (1 + 0.08 * r()) : 0.22;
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
// Violin body: a direct path plus air, wood and bridge resonances; the channels differ slightly.
inline std::vector<Mode> bodyModes(int ch, double r) {
        std::vector<Mode> modes = {{278,20,2.6,r}, {405,28,1,r}, {462,30,2,r}, {552,32,2,r}, {700,24,1.1,r}, {860,26,.8,r}};
        Noise random{12345}, side{uint32_t(99 + ch)};
        for (double f = 980; f < 12000; f *= 1.042) {
            double hill = std::log2(f / 2700) / 0.7, hollow = std::log2(f / 1350) / 0.25;
            double gain = (0.08 + 0.16 * std::exp(-hill * hill)) * (1 - 0.4 * std::exp(-hollow * hollow))
                          * (f > 6500 ? std::pow(6500 / f, 1.6) : 1.0) * std::pow(10.0, 0.5 * random());
            double sign = 1;
            double freq = f * (1 + 0.02 * random() + 0.007 * side()), q = 70 + 45 * random();
            modes.push_back(Mode(freq, q, (random() < -0.1 ? -1 : 1) * sign * gain, r));
        }
        return modes;
}
// Half-octave equaliser from 220 Hz, fitted to the harmonics of recorded solo violin notes.
constexpr double EQ_DB[24] = {-12.4,-1.3,8.8,-14.5,-7.6,13.2,-3.3,-3.0,2.8,2.2,-3.1,-3.1,-0.3,0.5,1.9,-0.1,0.9,1.9,1.5,-2.7,-1.7,-7.2,-8.2,-9.4};
struct Peak {
    double b0, b1, b2, a2, x1 = 0, x2 = 0, y1 = 0, y2 = 0;
    Peak(double f, double db, double sr) {
        double A = std::pow(10, db / 40), w = 2 * PI * f / sr, al = std::sin(w) / 8, a0 = 1 + al / A;
        b0 = (1 + al * A) / a0; b1 = -2 * std::cos(w) / a0; b2 = (1 - al * A) / a0; a2 = (1 - al / A) / a0;
    }
    double run(double x) {
        double y = b0 * x + b1 * (x1 - y1) + b2 * x2 - a2 * y2;
        x2 = x1; x1 = x; y2 = y1; y1 = y; return y;
    }
};
struct Body {
    Delay open[2][4]; double soft[2][4] = {}, openLength[4];
    std::vector<Peak> eq[2];
    std::vector<Mode> modes[2]; double before[2] = {}, high[2] = {}, warm[2] = {}, h, presence;
    explicit Body(int sr) : h(std::exp(-2 * PI * 170 / sr)), presence(1 - std::exp(-2 * PI * 3000 / sr)) {
        for (int i = 0; i < 4; ++i) openLength[i] = sr / midiHz(55 + 7 * i) - 1;   // G D A E
        for (int ch = 0; ch < 2; ++ch) {
            modes[ch] = bodyModes(ch, sr);
            for (int i = 0; i < 24; ++i) eq[ch].push_back(Peak(220 * std::pow(2, i * 0.25), EQ_DB[i], sr));
        }
    }
    void process(std::vector<float>& m) {
        for (size_t i = 0; i < m.size(); ++i) {
            int c = i & 1; double x = m[i];
            double ring = 0;
            for (int j = 0; j < 4; ++j) {
                double d = open[c][j].read(openLength[j]);
                soft[c][j] += 0.5 * (d - soft[c][j]);
                open[c][j].write(float(0.0025 * x + 0.99 * soft[c][j]));
                ring += d;
            }
            x += ring;
            high[c] = h * (high[c] + x - before[c]); before[c] = x;
            warm[c] += presence * (x - warm[c]);
            double y = 0.55 * high[c] + 1.1 * (x - warm[c]);
            for (auto& mode : modes[c]) y += mode.run(x);
            for (auto& peak : eq[c]) y = peak.run(y);
            m[i] = float(BODY_GAIN * y);
        }
    }
};
inline void limit(std::vector<float>& m) {
    for (float& v : m) {
        float a = std::fabs(v);
        if (a > 0.8f) v = std::copysign(0.8f + 0.19f * std::tanh((a - 0.8f) / 0.19f), v);
    }
}
// Output path of a held key: blocks go through body and room to the sink (0 hold, 1 released, 2 stop).
struct Live {
    Body body; acoustics::Reverb room; std::function<int(std::vector<float>&)> sink;
    std::vector<float> block; int state = 0;
    Live(int sr, int space, float amount, std::function<int(std::vector<float>&)> out)
        : body(sr), room(sr, space, amount), sink(std::move(out)) {}
    int push(float l, float r) {
        block.push_back(l); block.push_back(r);
        if (block.size() == 2048) { body.process(block); room.process(block); limit(block); state = sink(block); block.clear(); }
        return state;
    }
};
// Rosin friction curve (static 1.2 falling to 0.35), solved against the string each sample, with
// hysteresis: a slipping string keeps slipping for as long as a sliding solution exists.
struct Friction {
    bool slipping = false; double v0 = 0.18;   // rounder curve = smoother tone
    double run(double dv, double force) {
        const double mus = 1.2, mud = 0.35;
        double s = std::fabs(dv);
        if (!slipping && s <= force * mus) return dv;
        double c = s - force * mud, disc = (v0 - c) * (v0 - c) - 4 * v0 * (force * mus - s);
        if (disc >= 0) {
            double u = (c - v0 + std::sqrt(disc)) / 2;
            if (u > 0) { slipping = true; return std::copysign(s - u, dv); }
        }
        slipping = false;
        return dv;
    }
};
struct String {
    Delay neck, bridge, twistNeck, twistBridge; double lp = 0; Friction grip;
    double run(double loop, double beta, double pole, double gain, double bow, double force,
               double noise, double hit) {
        double in = bridge.read(loop * beta);
        lp = (1 - pole) * gain * in + pole * lp;
        double br = -lp, nut = -neck.read(loop * (1 - beta)), add = 0, twist = 0;
        // torsional waves travel about five times faster and are heavily damped
        double tb = -0.8 * twistBridge.read(std::max(1.0, loop * beta / 5.2));
        double tn = -0.8 * twistNeck.read(std::max(1.0, loop * (1 - beta) / 5.2));
        if (force > 1e-6) {
            add = grip.run(bow - (br + nut + tb + tn), force);
            if (grip.slipping) add *= 1 + noise;   // rosin grain, only while sliding
            twist = 0.25 * add; add *= 0.75;   // share by the two wave impedances
        } else grip.slipping = false;
        neck.write(float(br + add + hit)); bridge.write(float(nut + add + hit));
        twistNeck.write(float(tb + twist)); twistBridge.write(float(tn + twist));
        return in;
    }
};

// One bowed line: a single note, or a slurred chain that shares bow, vibrato and string.
inline void phrase(std::vector<float>& out, int sr, const std::vector<N>& p, int bpm, const float* k,
                   const int* curve, int curveCount, Live* live = nullptr) {
    auto at = [&](int step) { return size_t((long long)step * sr * 15 / bpm); };
    size_t begin = at(p[0].start), total = at(p.back().start + p.back().len) + sr * 6 / 10, i = 0;
    String strings[2]; int which = 0;
    Noise noise{uint32_t(p[0].midi * 7919 + p[0].start * 31 + 1)};
    double mid = p[0].midi, pitch = mid, level = -1, tone = 0, low = 0, hiss = 0, drift = 0,
           loop = 0, ringLoop = 0, pan = p[0].pan;
    bool ringing = false;
    std::vector<std::vector<float>> curves;
    for (auto& n : p) curves.push_back(n.points ? std::vector<float>(n.bend, n.bend + 2 * n.points)
        : autoBend(n.midi, n.start, live ? 64 : n.len, n.art, bpm, k[2], k[3]));
    long long releaseAt = -1;
    double soft = 0;
    std::vector<std::pair<size_t, int>> expr;   // this track's Expression lane
    for (int c = 0; c + 2 < curveCount; c += 3) if (curve[c] == p[0].track) expr.push_back({at(curve[c+1]), curve[c+2]});
    size_t e = 0;
    double cents = curves[0][1], bend = cents, express = expr.empty() ? 1.0 : expr[0].second / 96.0;
    for (size_t t = begin; t < total && (live || 2 * t + 1 < out.size()); ++t) {
        while (i + 1 < p.size() && t >= at(p[i + 1].start)) {
            int jump = std::abs(p[i + 1].midi - p[i].midi);
            ++i;
            if (jump > 5 && k[7] < 0.7f) {   // string crossing: the old string rings while the bow moves over
                ringLoop = loop; ringing = true; which ^= 1; strings[which] = String();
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
        if ((t & 31) == 0) cents = curveAt(curves[i].data(), int(curves[i].size() / 2), live ? (since < 8 ? since : 4 + std::fmod(since - 4, 4.0)) / 8 : std::min(1.0, since / length));
        bend += (cents - bend) * 0.004;
        double f = 440.0 * std::pow(2.0, (pitch + bend / 100 - 69) / 12.0);
        while (e + 1 < expr.size() && expr[e + 1].first <= t) ++e;
        double x = expr.empty() ? 96 : expr[e].second;
        if (e + 1 < expr.size() && t > expr[e].first)
            x += (expr[e+1].second - x) * double(t - expr[e].first) / double(expr[e+1].first - expr[e].first);
        express += (x / 96.0 - express) * 0.002;
        double want = n.vel / 127.0 * (0.3 + 0.7 * k[0]) * express;
        level = level < 0 ? want : level + (want - level) * (1 - std::exp(-1.0 / (sr * 0.06)));
        double stopAt = n.art == SPICCATO ? 0.075 : !live ? dur * s.hold : n.art == STACCATO ? 0.14
                        : releaseAt >= 0 ? double(releaseAt - (long long)at(n.start)) / sr : 1e9;
        bool lifted = last && since > stopAt;
        double env = std::min(1.0, age / (STYLE[p[0].art].att * (1 + std::max(0.0, (75.0 - n.vel) / 25))));
        env = env * env * (3 - 2 * env);
        if (lifted) env *= std::max(0.0, 1 - (since - stopAt) / s.rel);
        if (n.art == SPICCATO) env = since < 0.075 ? std::sin(PI * since / 0.075) : 0;   // one bounce
        double accent = 1 + s.accent * std::exp(-since / 0.045);
        double swell = dur > 0.6 ? 1 + 0.18 * std::sin(PI * std::min(1.0, since / dur)) : 1;
        double change = (since - 0.012) / 0.016;
        double dip = slurred ? 1 - 0.22 * std::exp(-change * change) : 1;   // finger change
        double rock = 1 + std::clamp(0.017 * bend, -0.25, 0.25);   // the vibrating finger rocks
        double speed = rock * (0.03 + 0.17 * level) * env * accent * swell * dip * (1 + 3 * drift);
        if (n.art == TREMOLO) speed *= std::tanh(3 * std::sin(2 * PI * 6.5 * since + 0.4));   // real bow reversals
        // bow force as a share of Schelleng's maximum for this speed and position; it lifts with the bow
        double beta = (s.beta > 0 ? s.beta : 0.1 + 0.16 * k[5]) * (1 + std::clamp(4 * drift, -0.12, 0.12));
        double force = pluck ? 0 : (FORCE_LO + 0.6 * k[4]) * s.press * (0.03 + 0.17 * level) / (0.85 * beta)
                       * env * (1 + 0.5 * s.accent * std::exp(-since / 0.03))
                       * std::pow(std::min(1.0, 600 / f), HIGH_EASE);
        double bite = slurred ? 0.3 * std::exp(-since / 0.01) : (0.5 + s.accent) * std::exp(-age / 0.02);
        // Clean up to the middle of the Bow pressure knob; above it the bow digs in and grinds.
        double grit = std::clamp((k[4] - 0.5) * 2, 0.0, 1.0);
        double grain = hiss * (0.004 + 0.2 * grit) * std::min(s.noise, 1.5) * (1 + bite);
        force *= 1 + 0.5 * grit * grit;
        if (lifted) { double c = std::min(1.0, env / 0.3); force *= c * c; }   // lift cleanly, no chatter
        strings[which].grip.v0 = 0.18 - 0.145 * grit;
        double pole = std::clamp(0.52 - 0.2 * k[6] - 0.2 * level + (n.midi < 62 ? 0.07 : n.midi < 69 ? 0.03 : n.midi < 76 ? 0.0 : -0.03), 0.14, 0.7);
        double o = 2 * PI * f / sr;
        loop = sr / f - std::atan2(pole * std::sin(o), 1 - pole * std::cos(o)) / o;
        double hit = 0;
        if (pluck && since * sr < loop) {   // a released displacement at the pluck point, not a noise burst
            double point = n.art == PIZZICATO ? 0.13 : 0.06;
            soft += ((since * sr < point * loop ? 1 - point : -point) - soft)
                    * (n.art == PIZZICATO ? 0.2 + 0.3 * n.vel / 127.0 : 0.7);
            hit = soft * 0.34 * n.vel / 127.0;
        }
        double decay = std::clamp(1.3 * std::sqrt(196 / f), 0.35, 1.3) * (n.art == COLLEGNO ? 0.4 : 1.0);
        double ring = pluck ? std::pow(10.0, -3.0 / (f * decay)) : s.ring;
        double y = strings[which].run(loop, beta, pole, pluck || lifted ? ring : 0.97, speed, force, grain, hit);
        if (ringing) y += strings[1 - which].run(ringLoop, beta, pole, 0.975, 0, 0, 0, 0);

        double cut = std::min((5000 + 11000 * k[6] * (0.4 + level)) * s.bright, 18000.0);
        double c = std::exp(-2 * PI * cut / sr);
        tone = (1 - c) * y + c * tone;
        low += 0.11 * (tone - low);
        y = n.art == PONTICELLO ? 1.6 * (tone - 0.7 * low) : tone;
        if (!pluck) y += (white - hiss) * speed * (0.001 + 0.008 * grit * grit);   // bow "air"
        y *= (0.35 + 0.65 * express) * (0.2 + 0.8 * k[1]) * (pluck ? 1.4 : 1.0) * std::min(1.0, double(total - t) / (0.03 * sr));
        pan += (n.pan - pan) * 0.002;
        double angle = std::clamp(pan / 128.0, 0.0, 1.0) * PI / 2;
        float l = float(y * std::cos(angle) * 1.414), rr = float(y * std::sin(angle) * 1.414);
        if (!live) { out[2 * t] += l; out[2 * t + 1] += rr; continue; }
        int state = live->push(l, rr);
        if (state == 2) break;
        if (state == 1 && releaseAt < 0) { releaseAt = (long long)t; total = t + 2 * sr; }
        if (pluck && since > 2.5) break;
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

// Synthesises a held key block by block for as long as the sink keeps asking.
inline void hold(int midi, int vel, int art, int sr, const float* k, std::function<int(std::vector<float>&)> sink) {
    std::vector<N> n = {{midi, 0, 1 << 22, vel, art, 64, 0}};
    resolve(n, 120);
    Live live(sr, int(k[9]), k[8], std::move(sink));
    std::vector<float> none;
    phrase(none, sr, n, 120, k, nullptr, 0, &live);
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
    Body(sr).process(mix);
    acoustics::reverb(mix, sr, space, k[8]);
    limit(mix);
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
