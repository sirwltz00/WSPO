// VIOLIN: its acoustic identity. Per-articulation values, bow/string friction, string losses by register,
// torsion, open-string sympathy, body resonances and fitted equaliser, and the voice that brings them together.
// Playing techniques live in articulations/bowed_strings.h.
#pragma once
#include "../articulations/bowed_strings.h"
namespace wspo {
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
constexpr Technique VIOLIN_TECHNIQUE = {0.075, 0.14, 6.5, 7.5, 0.13, 0.06, 0.34, 1.3, 196};
inline std::vector<float> autoBend(int midi, int start, int len, int art, int bpm, float depth, float rate) {
    return autoBend(STYLE, midi, start, len, art, bpm, depth, rate);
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
struct Offline { int push(float, float) { return 0; } };
template <class Live = Offline>
void phrase(std::vector<float>& out, int sr, const std::vector<N>& p, int bpm, const float* k,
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
            if (crossesString(jump, k[7])) {   // string crossing: the old string rings while the bow moves over
                ringLoop = loop; ringing = true; which ^= 1; strings[which] = String();
                mid = pitch = p[i].midi;
            }
        }
        const N& n = p[i]; const Style& s = STYLE[n.art];
        double since = double(t - at(n.start)) / sr, age = double(t - begin) / sr;
        double dur = double(at(n.start + n.len) - at(n.start)) / sr;
        bool pluck = isPlucked(n.art), last = i + 1 == p.size(), slurred = i > 0;
        double white = noise();
        hiss += 0.35 * (white - hiss);
        drift += 0.0006 * (noise() - drift);

        double goal = n.midi + trillOffset(n.art, since, VIOLIN_TECHNIQUE);
        double glide = glideTime(n.art, k[7]);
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
        double stopAt = bowStopTime(n.art, s, dur, live != nullptr, releaseAt >= 0,
                                    double(releaseAt - (long long)at(n.start)) / sr, VIOLIN_TECHNIQUE);
        bool lifted = last && since > stopAt;
        double env = bowEnvelope(n.art, s, STYLE[p[0].art].att, n.vel, age, since, stopAt, lifted, VIOLIN_TECHNIQUE);
        double accent = accentShape(s, since), swell = phraseSwell(dur, since), dip = fingerChange(slurred, since);
        double rock = 1 + std::clamp(0.017 * bend, -0.25, 0.25);   // the vibrating finger rocks
        double speed = rock * (0.03 + 0.17 * level) * env * accent * swell * dip * (1 + 3 * drift);
        speed *= bowReversal(n.art, since, VIOLIN_TECHNIQUE);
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
        double hit = pluck ? pluckExcitation(n.art, n.vel, since * sr, loop, soft, VIOLIN_TECHNIQUE) : 0;
        double ring = pluck ? pluckRing(n.art, f, VIOLIN_TECHNIQUE) : s.ring;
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
}
