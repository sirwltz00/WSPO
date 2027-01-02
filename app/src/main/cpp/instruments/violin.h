// VIOLIN: its acoustic identity. Per-articulation values, bow/string friction, string losses by register,
// torsion, open-string sympathy, body resonances and register-aware tonal contour, and the voice that brings them together.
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
constexpr Technique VIOLIN_TECHNIQUE = {0.06, 0.09, 6.5, 7.5, 0.13, 0.06, 0.34, 1.3, 196, 3.2};

// Distinct open-string identities. The chosen string is the highest open string
// that can play the pitch within a practical two-octave stopped range. This is a
// deterministic default fingering, not a claim to solve every possible violin fingering.
struct StringProfile {
    double loopLoss, spectralCut, bowPressure, bowPosition, torsionShare, rosin;
};
constexpr StringProfile VIOLIN_STRINGS[4] = {
    { 0.065, 0.90, 1.045, 1.035, 0.22, 1.06 }, // G: wound, darker, heavier response
    { 0.035, 0.95, 1.025, 1.018, 0.23, 1.03 }, // D: wound, warm middle-low register
    { 0.000, 1.00, 1.000, 1.000, 0.25, 1.00 }, // A: balanced reference string
    {-0.035, 1.055, 0.975, 0.978, 0.28, 0.97 } // E: plain, bright, light response
};
inline int violinStringIndex(int midi) {
    constexpr int open[4] = {55, 62, 69, 76};
    int selected = 0, smallestStop = 1000;
    for (int i = 0; i < 4; ++i) {
        const int stopped = midi - open[i];
        if (stopped >= 0 && stopped <= 24 && stopped < smallestStop) {
            selected = i;
            smallestStop = stopped;
        }
    }
    return selected;
}
inline std::vector<float> autoBend(int midi, int start, int len, int art, int bpm, float depth, float rate) {
    return autoBend(STYLE, midi, start, len, art, bpm, depth, rate);
}
// Violin body radiation model.
// The low modes approximate the A0 air resonance and the CBR/B1 corpus modes.
// A broad 2.4-2.6 kHz bridge hill and a separate ~3.5 kHz bridge feature shape
// the upper-middle spectrum. Fine modes above this region become progressively
// weaker: the violin's radiated response does not remain flat into the treble.
inline std::vector<Mode> bodyModes(int ch, double r) {
    const double side = ch == 0 ? -1.0 : 1.0;
    std::vector<Mode> modes;
    auto add = [&](double f, double q, double gain) {
        // Tiny channel offsets create a coherent stereo body, not chorus detuning.
        modes.emplace_back(f * (1.0 + side * 0.0035), q, gain * (1.0 - side * 0.025), r);
    };

    // Main acoustic signature: A0, weak CBR, and the two strongly-radiating B1 modes.
    add(278, 8.0, 0.34);   // A0: f-hole / cavity resonance
    add(408, 13.0, 0.045); // CBR: mechanically visible, relatively weak radiator
    add(475, 10.5, 0.34);  // B1-
    add(548, 10.0, 0.39);  // B1+

    // Lower and middle corpus modes. The irregular spacing is intentional: a wooden
    // shell is not a harmonic resonator, and its modes should not line up like a synth.
    add(690, 15, 0.090);
    add(835, 17, 0.080);
    add(1010, 19, 0.075);
    add(1215, 21, 0.072);
    add(1460, 23, 0.066);
    add(1735, 25, 0.060);
    add(2050, 27, 0.048);

    // Bridge hill: a broad response, not a stack of narrow, unrelated peaks.
    add(2460, 1.75, 0.30);
    add(3160, 18, 0.055);
    add(3500, 2.5, 0.145); // bridge rocking / upper bridge-filter feature

    // Increasing modal density with a restrained, naturally declining radiation level.
    Noise random{uint32_t(0x51A7u + ch * 977u)};
    for (double f = 4050; f < 10800; f *= 1.155) {
        double envelope = std::pow(4050.0 / f, 0.82);
        double gain = (0.030 * envelope) * (0.82 + 0.36 * (random() + 1.0) * 0.5);
        double freq = f * (1.0 + side * 0.002 + 0.0015 * random());
        double q = 22.0 + 13.0 * std::log2(f / 4000.0);
        double polarity = random() < 0.0 ? -1.0 : 1.0;
        modes.emplace_back(freq, q, polarity * gain, r);
    }
    return modes;
}

// Broad, low-Q tonal contour. This replaces the previous steep 24-band cascade:
// a violin body has resonances and a bridge hill, not a sequence of narrow graphic-EQ bands.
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
struct Body {
    Delay open[2][4];
    double soft[2][4] = {}, openLength[4];
    std::vector<ViolinPeak> contour[2];
    std::vector<Mode> modes[2];
    ViolinHighPass directLowCut[2];
    double before[2] = {}, high[2] = {}, lowMid[2] = {};
    double h, lowMidCoeff;
    explicit Body(int sr)
        : h(std::exp(-2.0 * PI * 155.0 / sr)),
          lowMidCoeff(1.0 - std::exp(-2.0 * PI * 1450.0 / sr)),
          directLowCut{ViolinHighPass(225.0, 0.707, sr), ViolinHighPass(225.0, 0.707, sr)} {
        for (int i = 0; i < 4; ++i) openLength[i] = sr / midiHz(55 + 7 * i) - 1; // G, D, A, E
        for (int ch = 0; ch < 2; ++ch) {
            modes[ch] = bodyModes(ch, sr);
            contour[ch].emplace_back(850, -0.55, 0.85, sr);
            contour[ch].emplace_back(1200, 0.85, 0.62, sr); // broad nasal / wood response
            contour[ch].emplace_back(1750, -0.65, 0.90, sr);
            contour[ch].emplace_back(5050, -0.75, 0.85, sr);
            contour[ch].emplace_back(6900, -2.10, 0.80, sr);
            contour[ch].emplace_back(10100, -4.40, 0.78, sr);
        }
    }
    void process(std::vector<float>& m) {
        for (size_t i = 0; i < m.size(); ++i) {
            int c = int(i & 1);
            double x = m[i];
            double ring = 0.0;
            // Quiet sympathetic response of the four open strings.
            for (int j = 0; j < 4; ++j) {
                double d = open[c][j].read(openLength[j]);
                soft[c][j] += 0.5 * (d - soft[c][j]);
                open[c][j].write(float(0.0022 * x + 0.989 * soft[c][j]));
                ring += d;
            }
            x += ring;

            // The direct bridge/body path retains the note's identity; body modes
            // and the bridge hill then color it instead of replacing it with a pad.
            high[c] = h * (high[c] + x - before[c]);
            before[c] = x;
            lowMid[c] += lowMidCoeff * (x - lowMid[c]);
            // The direct bridge path is not the whole violin: low notes sit below
            // the strongest body radiation and should not pass through unchanged.
            // Keep the A0/B1 modes as independent radiation paths around it.
            double direct = 0.79 * x + 0.105 * high[c] + 0.055 * (x - lowMid[c]);
            double y = directLowCut[c].run(direct);
            for (auto& mode : modes[c]) y += mode.run(x);
            for (auto& band : contour[c]) y = band.run(y);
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
    double torsionShare = 0.25;
    // A finger drops or lifts: the same vibration carries on at the new string length.
    static void stretch(Delay& d, double from, double to) {
        const Delay old = d;
        const int count = std::min(4000, int(to) + 8);
        for (int i = 1; i <= count; ++i) d.b[(d.w - i) & 4095] = old.read(std::max(1.0, i * from / to));
    }
    void retune(double from, double to, double beta) {
        stretch(neck, from * (1 - beta), to * (1 - beta)); stretch(bridge, from * beta, to * beta);
        stretch(twistNeck, from * (1 - beta) / 5.2, to * (1 - beta) / 5.2);
        stretch(twistBridge, from * beta / 5.2, to * beta / 5.2);
    }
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
            twist = torsionShare * add; add *= (1.0 - torsionShare); // string-dependent torsional coupling
        } else grip.slipping = false;
        neck.write(float(br + add + hit)); bridge.write(float(nut + add + hit));
        twistNeck.write(float(tb + twist)); twistBridge.write(float(tn + twist));
        return in;
    }
};

// One bowed line: a single note, or a slurred chain that shares bow, vibrato and string.
struct Offline { int push(float, float) { return 0; } double expression() const { return -1; } };
template <class Live = Offline>
void phrase(std::vector<float>& out, int sr, const std::vector<N>& p, int bpm, const float* k,
                   const int* curve, int curveCount, Live* live = nullptr, std::vector<float>* trace = nullptr) {
    auto at = [&](int step) { return size_t((long long)step * sr * 15 / bpm); };
    size_t begin = at(p[0].start), total = at(p.back().start + p.back().len) + sr * 6 / 10, i = 0;
    String strings[2]; int which = 0;
    Noise noise{uint32_t(p[0].midi * 7919 + p[0].start * 31 + 1)};
    double pitch = p[0].midi, pitchFrom = pitch, pitchTo = pitch;
    size_t pitchTransitionStart = begin;
    double pitchTransitionFrames = 0.0;
    double level = -1, tone = 0, low = 0, hiss = 0, drift = 0,
           loop = 0, ringLoop = 0, pan = p[0].pan;
    bool ringing = false;
    double tail = 0, tailFade = 1, lastBeta = 0.15, mute = 0;
    size_t changed = 0; bool crossed = false;

    // Small, repeatable performance differences: bow speed +/-10%, bow pressure
    // +/-5%, bow contact point +/-0.004, and a restrained texture variation.
    // Seed by note identity so offline renders remain deterministic.
    double bowSpeedVariation = 1.0, bowForceVariation = 1.0;
    double bowPositionVariation = 0.0, textureVariation = 1.0, contactVariation = 1.0;
    auto varyGesture = [&](const N& note) {
        const uint32_t seed = uint32_t(note.midi + 1) * 73856093u
                            ^ uint32_t(note.start + 1) * 19349663u
                            ^ uint32_t(note.track + 1) * 83492791u;
        Noise variation{seed};
        auto unit = [&]() { return 0.5 * (variation() + 1.0); };
        bowSpeedVariation = 0.90 + 0.20 * unit();
        bowForceVariation = 0.95 + 0.10 * unit();
        bowPositionVariation = (unit() - 0.5) * 0.008;
        textureVariation = 0.96 + 0.08 * unit();
        contactVariation = 0.90 + 0.20 * unit();
    };
    varyGesture(p[0]);
    std::vector<std::vector<float>> curves;
    for (auto& n : p) curves.push_back(n.points ? std::vector<float>(n.bend, n.bend + 2 * n.points)
        : autoBend(n.midi, n.start, live ? 64 : n.len, n.art, bpm, k[2], k[3]));
    long long releaseAt = -1;
    double soft = 0;
    std::vector<std::pair<size_t, int>> expr;   // this track's Expression lane
    for (int c = 0; c + 2 < curveCount; c += 3) if (curve[c] == p[0].track) expr.push_back({at(curve[c+1]), curve[c+2]});
    size_t e = 0;
    double cents = curves[0][1], bend = cents, express = expr.empty() ? 1.0 : expr[0].second / 96.0;
    for (size_t t = begin; t < total && (live || trace || 2 * t + 1 < out.size()); ++t) {
        while (i + 1 < p.size() && t >= at(p[i + 1].start)) {
            ++i;
            const int jump = std::abs(p[i].midi - p[i - 1].midi);
            crossed = violinStringIndex(p[i].midi) != violinStringIndex(p[i - 1].midi);
            pitchFrom = pitch;
            pitchTo = p[i].midi;
            pitchTransitionStart = t;
            if (cleanSlur(k[7])) {   // no slide: retune the vibrating string, let the old note ring over it
                if (!trace && loop > 0) {
                    strings[1 - which] = strings[which]; ringLoop = loop; ringing = true;
                    tail = crossed ? 0.8 : 0.4;
                    tailFade = std::exp(-1.0 / (sr * (crossed ? 0.09 : 0.022)));
                    strings[which].retune(loop, loop * std::pow(2.0, (pitch - pitchTo) / 12), lastBeta);
                    changed = t;
                }
                pitch = pitchTo;
                pitchTransitionFrames = 0.0;
            } else {
                Noise vary{uint32_t(p[i].midi + 3) * 2654435761u ^ uint32_t(p[i].start + 7) * 2246822519u};
                pitchTransitionFrames = legatoTransitionTime(jump, k[7], 1.0 + 0.1 * vary()) * sr;
            }
            varyGesture(p[i]);
        }
        const N& n = p[i];
        const int stringIndex = violinStringIndex(n.midi);
        const StringProfile& stringProfile = VIOLIN_STRINGS[stringIndex];
        strings[which].torsionShare = stringProfile.torsionShare;
        Style s = STYLE[n.art];
        s.bright *= textureVariation;
        s.noise *= textureVariation;
        if (s.beta > 0.0) s.beta = std::clamp(s.beta + bowPositionVariation, 0.015, 0.45);
        double since = double(t - at(n.start)) / sr, age = double(t - begin) / sr;
        double dur = double(at(n.start + n.len) - at(n.start)) / sr;
        bool pluck = isPlucked(n.art), last = i + 1 == p.size(), slurred = i > 0;
        double white = noise();
        hiss += 0.35 * (white - hiss);
        drift += 0.0006 * (noise() - drift);

        Technique noteTechnique = VIOLIN_TECHNIQUE;
        noteTechnique.spiccatoContact *= contactVariation;
        noteTechnique.heldStaccato *= contactVariation;
        noteTechnique.tremoloHz *= contactVariation;
        noteTechnique.trillHz *= contactVariation;
        noteTechnique.pizzPoint *= contactVariation;
        noteTechnique.colLegnoPoint *= contactVariation;
        noteTechnique.pizzDecay *= textureVariation;
        noteTechnique.pluckLevel *= bowForceVariation;
        const double goal = n.midi + trillOffset(n.art, since, noteTechnique);
        if (pitchTransitionFrames > 0.0) {
            const double progress = double(t - pitchTransitionStart) / pitchTransitionFrames;
            const double eased = smootherStep(progress);
            pitch = pitchFrom + (pitchTo - pitchFrom) * eased;
            // A tiny, transient finger-contact deviation (less than two cents) adds
            // life to the transfer without turning the slur into a pitch-bend effect.
            if (progress > 0.0 && progress < 1.0)
                pitch += 0.012 * std::sin(PI * std::clamp(progress, 0.0, 1.0));
            if (progress >= 1.0) { pitch = pitchTo; pitchTransitionFrames = 0.0; }
        } else pitch = goal;
        double length = dur > 0 ? dur : 1;
        if ((t & 31) == 0) cents = curveAt(curves[i].data(), int(curves[i].size() / 2), live ? (since < 8 ? since : 4 + std::fmod(since - 4, 4.0)) / 8 : std::min(1.0, since / length));
        bend += (cents - bend) * 0.004;
        const double tension = n.art == PIZZICATO ? 0.12 * std::exp(-since / 0.035) : 0.0;   // a pluck starts sharp
        double f = 440.0 * std::pow(2.0, (pitch + tension + bend / 100 - 69) / 12.0);
        if (trace) {   // the pitch this voice really plays, for the piano roll
            if ((t - begin) % 480 == 0 && t < at(p.back().start + p.back().len)) {
                trace->push_back(float(double(t) / sr)); trace->push_back(float(pitch + tension + bend / 100));
            }
            continue;
        }
        while (e + 1 < expr.size() && expr[e + 1].first <= t) ++e;
        double x = expr.empty() ? 96 : expr[e].second;
        if (e + 1 < expr.size() && t > expr[e].first)
            x += (expr[e+1].second - x) * double(t - expr[e].first) / double(expr[e+1].first - expr[e].first);
        if (live && live->expression() >= 0) x = live->expression() * 96;   // played live
        express += (x / 96.0 - express) * 0.002;
        double want = n.vel / 127.0 * (0.3 + 0.7 * k[0]) * express;
        level = level < 0 ? want : level + (want - level) * (1 - std::exp(-1.0 / (sr * 0.06)));
        double stopAt = bowStopTime(n.art, s, dur, live != nullptr, releaseAt >= 0,
                                    double(releaseAt - (long long)at(n.start)) / sr, noteTechnique);
        bool lifted = last && since > stopAt;
        double env = bowEnvelope(n.art, s, STYLE[p[0].art].att, n.vel, age, since, stopAt, lifted, noteTechnique);
        const Stroke stroke = bowStroke(n.art, since, dur, noteTechnique);
        double swell = phraseSwell(dur, since), dip = fingerChange(slurred, since);
        double rock = 1 + std::clamp(0.017 * bend, -0.25, 0.25);   // the vibrating finger rocks
        double speed = rock * (0.03 + 0.17 * level) * env * stroke.speed * swell * dip * (1 + 3 * drift)
                     * bowSpeedVariation;
        speed *= bowReversal(n.art, since, noteTechnique);
        // Bow force is compensated against the current speed and contact point.
        // The small per-note pressure change is intentional performance variation.
        double beta = (s.beta > 0 ? s.beta : 0.1 + 0.16 * k[5] + bowPositionVariation)
                    * stringProfile.bowPosition * (1 + std::clamp(4 * drift, -0.12, 0.12));
        double force = pluck ? 0 : (FORCE_LO + 0.6 * k[4]) * s.press * stringProfile.bowPressure
                       * (0.03 + 0.17 * level) / (0.85 * beta)
                       * env * stroke.force * bowForceVariation
                       * std::pow(std::min(1.0, 600 / f), HIGH_EASE);
        double bite = slurred ? 0.3 * std::exp(-since / 0.01) : (0.5 + s.accent) * std::exp(-age / 0.02);
        // Clean up to the middle of the Bow pressure knob; above it the bow digs in and grinds.
        double grit = std::clamp((k[4] - 0.5) * 2, 0.0, 1.0);
        double grain = hiss * (0.004 + 0.2 * grit) * std::min(s.noise, 1.5) * (1 + bite);
        force *= 1 + 0.5 * grit * grit;
        if (lifted) { double c = std::min(1.0, env / 0.3); force *= c * c; }   // lift cleanly, no chatter
        strings[which].grip.v0 = (0.18 * stringProfile.rosin) - 0.145 * grit;
        // The wound G and D strings lose upper partial energy faster than the thin A/E strings.
        // Keep the feedback loss register-aware, but avoid making the lower strings unnaturally dull.
        double stringRegister = std::clamp((n.midi - 55.0) / 38.0, 0.0, 1.0);
        double pole = std::clamp(0.52 - 0.11 * k[6] - 0.10 * level + stringProfile.loopLoss,
                                 0.22, 0.68);
        double o = 2 * PI * f / sr;
        loop = sr / f - std::atan2(pole * std::sin(o), 1 - pole * std::cos(o)) / o;
        double hit = pluck ? pluckExcitation(n.art, n.vel, since * sr, loop, soft, noteTechnique) : 0;
        double ring = pluck ? pluckRing(n.art, f, noteTechnique) : s.ring;
        lastBeta = beta;
        const double sinceChange = changed ? double(t - changed) / sr : 1.0;
        if (sinceChange < 0.002) hit += white * 0.004 * level;   // fingertip striking the string
        double y = strings[which].run(loop, beta, pole, pluck || lifted ? ring : sinceChange < 0.007 ? 0.93 : 0.97, speed, force, grain, hit);
        if (ringing) {
            if (crossed) y *= 1 - 0.55 * std::exp(-sinceChange / 0.012);   // bow rolls onto the new string
            y += tail * strings[1 - which].run(ringLoop, beta, pole, 0.975, 0, 0, 0, 0);
            tail *= tailFade;
        }

        // Register-dependent string damping: the G/D region stays rounder, while
        // the upper A/E register retains a little more upper partial energy.
        // A second, gentle radiation-side roll-off prevents low-string partials from
        // retaining the raw bridge-wave edge. It rises smoothly through G, D, A and E.
        double cut = std::min((5600.0 + 1800.0 * stringRegister
                              + 1800.0 * k[6] * (0.25 + 0.75 * level))
                              * stringProfile.spectralCut * s.bright, 16000.0);
        double c = std::exp(-2 * PI * cut / sr);
        tone = (1 - c) * y + c * tone;
        low += 0.11 * (tone - low);
        y = n.art == PONTICELLO ? 1.6 * (tone - 0.7 * low) : tone;
        if (n.art == SORDINO) { mute += 0.29 * (y - mute); y = 1.35 * mute; }   // bridge mute
        if (n.art == COLLEGNO && since < 0.004) y += white * 0.15 * n.vel / 127.0;   // wood on string
        if (!pluck) {
            const double slipTexture = strings[which].grip.slipping ? 1.0 : 0.38;
            y += (white - hiss) * speed * (0.0015 + 0.009 * grit * grit)
               * s.noise * slipTexture * textureVariation; // friction-dependent bow / rosin texture
        }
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
