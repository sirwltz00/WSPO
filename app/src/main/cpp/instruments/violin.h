// VIOLIN: its acoustic identity. Per-articulation values, thermal rosin bow/string friction,
// two-polarization passive bridge coupling, cubic fractional delay, string stiffness dispersion,
// open vs. stopped string physics, sympathetic open-string resonance, and corpus radiativity.
// Playing techniques live in articulations/bowed_strings.h.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>
#include "../articulations/bowed_strings.h"

namespace wspo {

const Style STYLE[15] = {
    {.038,.12,1,0,.6,0,1,1,1,.985},        // 0: normal / legato
    {.028,.10,1,0,.8,0,1,1,.8,.985},       // 1: articulated
    {.048,.14,1,0,1.25,0,1,1,1,.985},      // 2: espressivo / marcato
    {.010,.04,.42,.5,0,0,1.15,1.1,1.4,.985}, // 3: staccato
    {.004,.02,.16,.9,0,0,1,1.2,2.5,.992},  // 4: spiccato
    {.020,.06,.85,.25,.4,0,1,1,1.1,.985},  // 5: detache
    {.008,.08,.75,1,.95,0,1.3,1.15,1.8,.985}, // 6: martele / sfz
    {.001,.02,0,0,0,0,1,.85,0,.995},       // 7: PIZZICATO
    {.075,.16,1,0,.55,0,.9,.35,.5,.982},   // 8: SORDINO
    {.025,.08,1,.2,0,0,1.1,1,2.0,.985},    // 9: tremolo
    {.032,.08,1,0,0,0,1,1,1,.985},         // 10: trill
    {.008,.03,.95,.15,0,0,1.05,1.05,1,.985}, // 11: sautille / ricochet
    {.001,.02,0,0,0,0,1,1.2,0,.972},       // 12: COLLEGNO
    {.045,.10,1,0,.5,.07,1.35,1.8,2.6,.985}, // 13: PONTICELLO
    {.075,.14,1,0,.6,.28,.75,.38,.5,.985}  // 14: TASTO
};

constexpr double BODY_GAIN = 0.72, FORCE_LO = 0.055, HIGH_EASE = 0.38;
static_assert(sizeof(STYLE) / sizeof(STYLE[0]) == ART_COUNT - 1, "one style per playable articulation");
constexpr Technique VIOLIN_TECHNIQUE = {0.06, 0.09, 6.5, 7.5, 0.13, 0.06, 0.34, 1.3, 196, 3.2};

// Distinct physical open-string identities (G3, D4, A4, E5).
// Wound G/D strings have heavier internal damping and higher torsional compliance;
// plain steel E has higher bending stiffness dispersion, crisp partials, and minimal torsion.
struct StringProfile {
    int openMidi;
    double nutCutoffHz, loopGain, dispersion, bowPressure, bowPosition, torsionShare, rosin, spectralCut;
};
constexpr StringProfile VIOLIN_STRINGS[4] = {
    { 55,  9200.0, 0.9922, -0.045, 1.060, 1.030, 0.200, 1.06, 0.92 }, // G3: wound silver/gut-feel, warm, higher torsion
    { 62, 11200.0, 0.9932, -0.065, 1.030, 1.015, 0.160, 1.03, 0.96 }, // D4: wound, lyrical middle-low register
    { 69, 13600.0, 0.9942, -0.095, 1.000, 1.000, 0.120, 1.00, 1.00 }, // A4: balanced reference string
    { 76, 16400.0, 0.9952, -0.145, 0.965, 0.975, 0.065, 0.96, 1.06 }  // E5: plain steel, crisp dispersion, bright, low torsion
};

inline int violinStringIndex(int midi) {
    int selected = 0, smallestStop = 1000;
    for (int i = 0; i < 4; ++i) {
        const int stopped = midi - VIOLIN_STRINGS[i].openMidi;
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

// 4-point cubic Lagrange fractional delay read on Delay::b.
// Preserves high harmonics of the Helmholtz corner across fractional sample positions
// without linear-interpolation dulling; strictly <= 1.0 magnitude everywhere.
inline double readDelay(const Delay& d, double delay) {
    delay = std::clamp(delay, 1.0, 4090.0);
    if (delay < 2.0) {
        const double f = delay - 1.0;
        const double x1 = d.b[(d.w - 1) & 4095];
        const double x2 = d.b[(d.w - 2) & 4095];
        return x1 + f * (x2 - x1);
    }
    const int i0 = int(std::floor(delay));
    const double f = delay - i0;
    const double xm1 = d.b[(d.w - (i0 - 1)) & 4095];
    const double x0  = d.b[(d.w - i0) & 4095];
    const double x1  = d.b[(d.w - (i0 + 1)) & 4095];
    const double x2  = d.b[(d.w - (i0 + 2)) & 4095];
    const double c0 = x0;
    const double c1 = -(1.0 / 3.0) * xm1 - 0.5 * x0 + x1 - (1.0 / 6.0) * x2;
    const double c2 = 0.5 * xm1 - x0 + 0.5 * x1;
    const double c3 = -(1.0 / 6.0) * xm1 + 0.5 * x0 - 0.5 * x1 + (1.0 / 6.0) * x2;
    return ((c3 * f + c2) * f + c1) * f + c0;
}

// Violin corpus & bridge radiativity model (Dünnwald / Bissinger / Mathews-Kohut profile).
// Features strong A0/B1- and B1+ signature modes, deep inter-modal antiresonances, a
// restrained 650-1350 Hz nasal saddle, a rich Bridge Hill (2.2-3.5 kHz) with dense high-Q
// plate modes for vibrato shimmer, and coherent L/R high-frequency multipole directivity
// (same modal poles in both ears, avoiding synthetic chorus detuning).
inline std::vector<Mode> bodyModes(int ch, double r) {
    const double side = ch == 0 ? -1.0 : 1.0;
    std::vector<Mode> modes;
    Noise dirRand{0x9E3779B9u};

    auto add = [&](double f, double q, double gain) {
        if (f >= 0.45 * r) return;
        const double rVar = dirRand();
        // Below 700 Hz the violin radiates nearly as a coherent monopole; above 700 Hz
        // plate modes radiate directionally with subtle L/R amplitude asymmetry.
        const double dirWeight = f < 700.0
            ? (1.0 - side * 0.015)
            : (1.0 + side * 0.14 * rVar);
        modes.emplace_back(f, q, gain * dirWeight, r);
    };

    // Region A (250-620 Hz): Signature corpus/air modes.
    add(278.0, 11.5,  0.92); // A0: Helmholtz f-hole cavity mode
    add(402.0, 15.0,  0.16); // CBR: weak radiator inside the A0/B1- trough
    add(468.0, 13.5,  0.86); // B1-: lower corpus breathing/bending mode
    add(548.0, 13.0,  1.06); // B1+: primary corpus radiating mode

    // Region B (650-1350 Hz): Dünnwald nasal/boxy band — kept restrained (~8-12 dB below B1+/BH)
    // with deep valleys and alternating modal polarity for woody clarity.
    add(685.0, 17.0,  0.23);
    add(795.0, 19.0,  0.19);
    add(920.0, 20.0, -0.22);
    add(1065.0, 21.0, 0.24);
    add(1225.0, 22.0, 0.25);

    // Region C (1380-4050 Hz): Brilliance, vibrato shimmer, and the Bridge Hill.
    add(1405.0, 23.0,  0.32);
    add(1575.0, 24.0, -0.34);
    add(1765.0, 25.0,  0.38);
    add(1960.0, 26.0,  0.44);
    add(2155.0, 27.0, -0.52);
    add(2335.0, 28.0,  0.62);
    add(2505.0, 28.0,  0.66);
    add(2685.0, 29.0, -0.58);
    add(2885.0, 30.0,  0.52);
    add(3115.0, 31.0,  0.44);
    add(3375.0, 32.0, -0.40);
    add(3670.0, 33.0,  0.34);
    add(3960.0, 34.0,  0.28);

    // Broad Bridge Hill & upper bridge-rocking response.
    add(2460.0, 2.1,  0.58);
    add(3420.0, 2.9,  0.26);

    // Region D (4250-10200 Hz): Fine high-frequency plate modes, rolling off naturally.
    Noise hiRand{0x51A7u};
    for (double f = 4280.0; f < 10200.0 && f < 0.45 * r; f *= 1.125) {
        const double envelope = std::pow(4280.0 / f, 1.15);
        const double amp = (0.24 * envelope) * (0.85 + 0.30 * (hiRand() + 1.0) * 0.5);
        const double q = 26.0 + 12.0 * std::log2(f / 4280.0);
        const double polarity = hiRand() < 0.0 ? -1.0 : 1.0;
        add(f, q, polarity * amp);
    }
    return modes;
}

struct Body {
    Delay open[2][4];
    double soft[2][4] = {}, openLength[4];
    double sympDc[2] = {}, sympDcCoeff, sympPole;
    std::vector<ViolinPeak> contour[2];
    std::vector<Mode> modes[2];
    ViolinHighPass subCut[2], bridgeDirectHp[2];
    double airLp[2] = {}, airCoeff;

    explicit Body(int sr)
        : sympDcCoeff(1.0 - std::exp(-2.0 * PI * 85.0 / sr)),
          sympPole(std::exp(-2.0 * PI * 7500.0 / sr)),
          subCut{ViolinHighPass(175.0, 0.707, sr), ViolinHighPass(175.0, 0.707, sr)},
          bridgeDirectHp{ViolinHighPass(1650.0, 0.65, sr), ViolinHighPass(1650.0, 0.65, sr)},
          airCoeff(std::exp(-2.0 * PI * 9600.0 / sr)) {
        for (int i = 0; i < 4; ++i) {
            const double fOpen = midiHz(VIOLIN_STRINGS[i].openMidi);
            const double w = 2.0 * PI * fOpen / sr;
            const double phaseDelay = std::atan2(sympPole * std::sin(w), 1.0 - sympPole * std::cos(w)) / w;
            openLength[i] = sr / fOpen - phaseDelay;
        }
        for (int ch = 0; ch < 2; ++ch) {
            modes[ch] = bodyModes(ch, sr);
            // Sculpt nasal saddle, gentle Bridge Hill focus, and smooth high-frequency wood absorption.
            contour[ch].emplace_back(920.0,  -1.35, 0.75, sr);
            contour[ch].emplace_back(2500.0,  0.90, 0.90, sr);
            contour[ch].emplace_back(5800.0, -1.40, 0.75, sr);
            contour[ch].emplace_back(8800.0, -3.60, 0.75, sr);
        }
    }

    void process(std::vector<float>& m) {
        for (size_t i = 0; i < m.size(); ++i) {
            const int c = int(i & 1);
            double x = m[i];

            // Sympathetic open-string resonators (phase-compensated to exact G3, D4, A4, E5).
            sympDc[c] += sympDcCoeff * (x - sympDc[c]);
            const double sx = x - sympDc[c];
            double ring = 0.0;
            for (int j = 0; j < 4; ++j) {
                const double d = readDelay(open[c][j], openLength[j]);
                soft[c][j] = (1.0 - sympPole) * 0.992 * d + sympPole * soft[c][j];
                open[c][j].write(float(0.0016 * sx + soft[c][j]));
                ring += d;
            }
            x += 0.65 * ring;

            // Sub-A0 corpus rolloff: zero dry string bypass in the low/mid register.
            const double bodyIn = subCut[c].run(x);
            double y = 0.0;
            for (auto& mode : modes[c]) y += mode.run(bodyIn);

            // Subtle upper-band bridge face feed above 1.65 kHz only.
            y += 0.14 * bridgeDirectHp[c].run(bodyIn);

            for (auto& band : contour[c]) y = band.run(y);
            airLp[c] = (1.0 - airCoeff) * y + airCoeff * airLp[c];
            m[i] = float(BODY_GAIN * airLp[c]);
        }
    }
};

// Thermal + Stribeck rosin friction model (Woodhouse 2003 style).
// Frictional heating during slip lowers yield stress dynamically and cools during stick,
// generating authentic capture hysteresis, crisp Helmholtz breakaway, and natural Guettler attack bite.
struct Friction {
    bool slipping = false;
    double v0Base = 0.018;
    double temp = 0.0;

    void reset() { slipping = false; temp = 0.0; }

    void cool(double dt, double bowSpeed) {
        slipping = false;
        const double tauCool = 0.00050 / (1.0 + 3.0 * std::fabs(bowSpeed));
        temp *= std::exp(-dt / tauCool);
    }

    double run(double dv, double force, double bowSpeed, double dt) {
        const double musCold = 1.22, mud = 0.34;
        const double mus = mud + (musCold - mud) / (1.0 + temp);
        const double v0 = std::max(0.007, v0Base + 0.09 * std::fabs(bowSpeed));
        const double s = std::fabs(dv);

        if (!slipping && s <= force * mus) {
            cool(dt, bowSpeed);
            return dv;
        }
        const double c = s - force * mud;
        const double disc = (v0 - c) * (v0 - c) - 4.0 * v0 * (force * mus - s);
        if (disc >= 0.0) {
            const double u = (c - v0 + std::sqrt(disc)) * 0.5;
            if (u > 0.0) {
                slipping = true;
                const double addMag = s - u;
                const double power = addMag * u;
                const double normScale = std::max(1e-4, force * (0.06 + std::fabs(bowSpeed)));
                const double targetTemp = std::min(5.0, 2.2 * power / normScale);
                const double aHeat = 1.0 - std::exp(-dt / 0.00011);
                temp += aHeat * (targetTemp - temp);
                return std::copysign(addMag, dv);
            }
        }
        cool(dt, bowSpeed);
        return dv;
    }
};

struct String {
    Delay neck, bridge, ortho, twistNeck, twistBridge;
    double lpNut = 0.0, lpBrH = 0.0, lpBrV = 0.0, orthoLp = 0.0;
    double apState = 0.0, apPrevIn = 0.0;
    double dcX = 0.0, dcY = 0.0;
    double torsionShare = 0.12;
    Friction grip;

    void clear() {
        neck = Delay{}; bridge = Delay{}; ortho = Delay{};
        twistNeck = Delay{}; twistBridge = Delay{};
        lpNut = lpBrH = lpBrV = orthoLp = 0.0;
        apState = apPrevIn = dcX = dcY = 0.0;
        grip.reset();
    }

    static void stretch(Delay& d, double from, double to) {
        const Delay old = d;
        const int count = std::min(4000, int(to) + 8);
        for (int i = 1; i <= count; ++i)
            d.b[(d.w - i) & 4095] = float(readDelay(old, std::max(1.0, i * from / to)));
    }

    void retune(double from, double to, double beta) {
        stretch(neck, from * (1.0 - beta), to * (1.0 - beta));
        stretch(bridge, from * beta, to * beta);
        stretch(ortho, from, to);
        stretch(twistNeck, std::max(2.0, from * (1.0 - beta) / 5.0), std::max(2.0, to * (1.0 - beta) / 5.0));
        stretch(twistBridge, std::max(2.0, from * beta / 5.0), std::max(2.0, to * beta / 5.0));
    }

    double run(double loop, double beta, double poleNut, double gainNut,
               double poleBr, double gainBr, double dispA,
               double bow, double force, double grain, double hit, int sr) {
        const double dt = 1.0 / sr;
        const double inBrH = readDelay(bridge, std::max(1.0, loop * beta));
        const double inNkH = readDelay(neck, std::max(2.0, loop * (1.0 - beta)));
        const double inBrV = readDelay(ortho, std::max(2.0, loop));

        // Passive 2-polarization bridge scattering matrix (tilted ~24 deg by soundpost asymmetry).
        constexpr double cosT = 0.9135, sinT = 0.4067;
        const double e1 =  cosT * inBrH + sinT * inBrV;
        const double e2 = -sinT * inBrH + cosT * inBrV;

        const double poleBr2 = std::min(0.45, poleBr + 0.085);
        const double gainBr2 = gainBr * 0.988;
        lpBrH = (1.0 - poleBr)  * gainBr  * e1 + poleBr  * lpBrH;
        lpBrV = (1.0 - poleBr2) * gainBr2 * e2 + poleBr2 * lpBrV;
        const double r1 = -lpBrH;
        const double r2 = -lpBrV;

        const double brReflH = cosT * r1 - sinT * r2;
        const double brReflV = sinT * r1 + cosT * r2;

        // Secondary polarization (vertical) full-loop damping + slight bow-hair contact loss.
        const double bowVLoss = force > 1e-6 ? 0.988 : 1.0;
        orthoLp = (1.0 - poleNut) * gainNut * bowVLoss * brReflV + poleNut * orthoLp;
        ortho.write(float(-orthoLp));

        // Primary string internal/finger damping and 1st-order stiffness dispersion at nut reflection
        // (traversed ~1x per full period, leaving the short bridge segment crisp).
        lpNut = (1.0 - poleNut) * gainNut * inNkH + poleNut * lpNut;
        const double apOut = dispA * lpNut + apPrevIn - dispA * apState;
        apPrevIn = lpNut;
        apState = apOut;
        const double nutRefl = -apOut;

        // Torsional waves (~5x transverse wave speed, heavily damped, gracefully faded above Nyquist limit).
        const double tbDelay = loop * beta / 5.0;
        const double tnDelay = loop * (1.0 - beta) / 5.0;
        const double tbMix = std::clamp((tbDelay - 1.2) / 0.8, 0.0, 1.0);
        const double tnMix = std::clamp((tnDelay - 1.2) / 0.8, 0.0, 1.0);
        const double tb = tbMix > 0.0 ? -0.78 * tbMix * readDelay(twistBridge, std::max(1.0, tbDelay)) : 0.0;
        const double tn = tnMix > 0.0 ? -0.78 * tnMix * readDelay(twistNeck, std::max(1.0, tnDelay)) : 0.0;

        double add = 0.0, twist = 0.0;
        if (force > 1e-6) {
            const double effForce = force * std::clamp(1.0 + grain, 0.60, 1.45);
            add = grip.run(bow - (brReflH + nutRefl + tb + tn), effForce, bow, dt);
            twist = torsionShare * add;
            add *= (1.0 - torsionShare);
        } else {
            grip.cool(dt, bow);
        }

        neck.write(float(brReflH + add + hit));
        bridge.write(float(nutRefl + add + hit));
        twistNeck.write(float(tb + twist));
        twistBridge.write(float(tn + twist));

        // Physical transverse bridge force along primary rocking axis + minor vertical radiation, DC-blocked.
        const double rawForce = 0.5 * ((e1 - r1) + 0.22 * (e2 - r2));
        const double dcPole = std::exp(-2.0 * PI * 20.0 / sr);
        const double y = rawForce - dcX + dcPole * dcY;
        dcX = rawForce;
        dcY = y;
        return y;
    }
};

// One bowed line: a single note, or a slurred chain that shares bow, vibrato and string.
struct Offline { int push(float, float) { return 0; } double expression() const { return -1; } };
template <class Live = Offline>
void phrase(std::vector<float>& out, int sr, const std::vector<N>& p, int bpm, const Params& k,
            const int* curve, int curveCount, Live* live = nullptr, std::vector<float>* trace = nullptr) {
    auto at = [&](int step) { return size_t((long long)step * sr * 15 / bpm); };
    size_t begin = at(p[0].start), total = at(p.back().start + p.back().len) + sr * 6 / 10, i = 0;
    String strings[2];
    int which = 0;
    Noise noise{uint32_t(p[0].midi * 7919 + p[0].start * 31 + 1)};
    double pitch = p[0].midi, pitchFrom = pitch, pitchTo = pitch;
    size_t pitchTransitionStart = begin;
    double pitchTransitionFrames = 0.0;
    double level = -1, tone = 0, hiss = 0, drift = 0,
           loop = 0, ringLoop = 0, pan = p[0].pan;
    bool ringing = false, fingerDrop = false;
    double air = 0;
    double tail = 0, tailFade = 1, lastBeta = 0.14, lastPoleBr = 0.05, lastPoleNut = 0.18, lastDisp = -0.08, mute = 0;
    size_t changed = 0;
    bool crossed = false;

    double bowSpeedVariation = 1.0, bowForceVariation = 1.0;
    double bowPositionVariation = 0.0, textureVariation = 1.0, contactVariation = 1.0;
    auto varyGesture = [&](const N& note) {
        const uint32_t seed = uint32_t(note.midi + 1) * 73856093u
                            ^ uint32_t(note.start + 1) * 19349663u
                            ^ uint32_t(note.track + 1) * 83492791u;
        Noise variation{seed};
        auto unit = [&]() { return 0.5 * (variation() + 1.0); };
        bowSpeedVariation = 0.91 + 0.18 * unit();
        bowForceVariation = 0.95 + 0.10 * unit();
        bowPositionVariation = (unit() - 0.5) * 0.008;
        textureVariation = 0.96 + 0.08 * unit();
        contactVariation = 0.90 + 0.20 * unit();
    };
    varyGesture(p[0]);

    std::vector<std::vector<float>> curves;
    for (auto& n : p)
        curves.push_back(n.points ? std::vector<float>(n.bend, n.bend + 2 * n.points)
                                  : autoBend(n.midi, n.start, live ? 64 : n.len, n.art, bpm, k.vibratoDepth, k.vibratoSpeed));
    long long releaseAt = -1;
    double soft = 0;
    std::vector<std::pair<size_t, int>> expr;
    for (int c = 0; c + 2 < curveCount; c += 3)
        if (curve[c] == p[0].track) expr.push_back({at(curve[c + 1]), curve[c + 2]});
    size_t e = 0;
    double cents = curves[0][1], bend = cents, express = expr.empty() ? 1.0 : expr[0].second / 96.0;

    for (size_t t = begin; t < total && (live || trace || 2 * t + 1 < out.size()); ++t) {
        while (i + 1 < p.size() && t >= at(p[i + 1].start)) {
            ++i;
            const int jump = std::abs(p[i].midi - p[i - 1].midi);
            crossed = violinStringIndex(p[i].midi) != violinStringIndex(p[i - 1].midi);
            fingerDrop = !crossed && (p[i].midi > p[i - 1].midi);
            pitchFrom = pitch;
            pitchTo = p[i].midi;
            pitchTransitionStart = t;
            if (cleanSlur(k.portamento)) {
                if (!trace && loop > 0) {
                    strings[1 - which] = strings[which];
                    ringLoop = loop;
                    ringing = true;
                    tail = crossed ? 0.85 : 0.35;
                    tailFade = std::exp(-1.0 / (sr * (crossed ? 0.11 : 0.022)));
                    if (crossed) {
                        // Physical string crossing: old string rings freely while bow engages a fresh string.
                        strings[which].clear();
                    } else {
                        strings[which].retune(loop, loop * std::pow(2.0, (pitch - pitchTo) / 12.0), lastBeta);
                    }
                    changed = t;
                }
                pitch = pitchTo;
                pitchTransitionFrames = 0.0;
            } else {
                Noise vary{uint32_t(p[i].midi + 3) * 2654435761u ^ uint32_t(p[i].start + 7) * 2246822519u};
                pitchTransitionFrames = legatoTransitionTime(jump, k.portamento, 1.0 + 0.1 * vary()) * sr;
            }
            varyGesture(p[i]);
        }

        const N& n = p[i];
        const int stringIndex = violinStringIndex(n.midi);
        const StringProfile& stringProfile = VIOLIN_STRINGS[stringIndex];
        const int stopped = std::max(0, n.midi - stringProfile.openMidi);
        const bool isOpen = (stopped == 0);
        strings[which].torsionShare = stringProfile.torsionShare;

        Style s = STYLE[n.art];
        s.bright *= textureVariation;
        s.noise *= textureVariation;
        if (s.beta > 0.0) s.beta = std::clamp(s.beta + bowPositionVariation, 0.015, 0.45);

        const double since = double(t - at(n.start)) / sr;
        const double age = double(t - begin) / sr;
        const double dur = double(at(n.start + n.len) - at(n.start)) / sr;
        const bool pluck = isPlucked(n.art), last = i + 1 == p.size(), slurred = i > 0;
        const double white = noise();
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
            if (progress > 0.0 && progress < 1.0)
                pitch += 0.012 * std::sin(PI * std::clamp(progress, 0.0, 1.0));
            if (progress >= 1.0) { pitch = pitchTo; pitchTransitionFrames = 0.0; }
        } else {
            pitch = goal;
        }

        const double length = dur > 0 ? dur : 1.0;
        if ((t & 31) == 0)
            cents = curveAt(curves[i].data(), int(curves[i].size() / 2),
                            live ? (since < 8 ? since : 4 + std::fmod(since - 4, 4.0)) / 8
                                 : std::min(1.0, since / length));
        bend += (cents - bend) * 0.004;

        // Plucks start slightly sharp proportional to pluck velocity; settles within ~35 ms.
        const double tension = n.art == PIZZICATO ? (0.04 + 0.10 * n.vel / 127.0) * std::exp(-since / 0.032) : 0.0;
        const double f = 440.0 * std::pow(2.0, (pitch + tension + bend / 100.0 - 69.0) / 12.0);
        if (trace) {
            if ((t - begin) % 480 == 0 && t < at(p.back().start + p.back().len)) {
                trace->push_back(float(double(t) / sr));
                trace->push_back(float(pitch + tension + bend / 100.0));
            }
            continue;
        }

        while (e + 1 < expr.size() && expr[e + 1].first <= t) ++e;
        double x = expr.empty() ? 96.0 : expr[e].second;
        if (e + 1 < expr.size() && t > expr[e].first)
            x += (expr[e + 1].second - x) * double(t - expr[e].first) / double(expr[e + 1].first - expr[e].first);
        if (live && live->expression() >= 0) x = live->expression() * 96.0;
        express += (x / 96.0 - express) * 0.002;

        const double want = n.vel / 127.0 * (0.3 + 0.7 * k.dynamics) * express;
        level = level < 0 ? want : level + (want - level) * (1.0 - std::exp(-1.0 / (sr * 0.055)));

        const double stopAt = bowStopTime(n.art, s, dur, live != nullptr, releaseAt >= 0,
                                          double(releaseAt - (long long)at(n.start)) / sr, noteTechnique);
        const bool lifted = last && since > stopAt;
        const double env = bowEnvelope(n.art, s, STYLE[p[0].art].att, n.vel, age, since, stopAt, lifted, noteTechnique);
        const Stroke stroke = bowStroke(n.art, since, dur, noteTechnique);
        const double swell = phraseSwell(dur, since), dip = fingerChange(slurred, since);
        const double rock = 1.0 + std::clamp(0.005 * bend, -0.08, 0.08);
        double speed = rock * (0.032 + 0.17 * level) * env * stroke.speed * swell * dip * (1.0 + 2.5 * drift)
                     * bowSpeedVariation;
        speed *= bowReversal(n.art, since, noteTechnique);

        const double beta = (s.beta > 0.0 ? s.beta : 0.105 + 0.155 * k.bowPosition + bowPositionVariation)
                          * stringProfile.bowPosition * (1.0 + std::clamp(4.0 * drift, -0.12, 0.12));

        // Bow pressure engages slightly ahead of speed during note onset for authentic Guettler "catch".
        const double forceEnv = lifted ? env : std::max(env, std::min(1.0, (0.38 + 0.40 * s.accent) * (age < 0.025 ? 1.0 : 0.0)));
        double force = pluck ? 0.0
                             : (FORCE_LO + 0.60 * k.bowPressure) * s.press * stringProfile.bowPressure
                               * (0.032 + 0.17 * level) / (0.85 * beta)
                               * forceEnv * stroke.force * bowForceVariation
                               * std::pow(std::min(1.0, 880.0 / f), HIGH_EASE);

        const double bite = slurred ? 0.35 * std::exp(-since / 0.012) : (0.60 + s.accent) * std::exp(-age / 0.022);
        const double grit = std::clamp((k.bowPressure - 0.52) * 2.08, 0.0, 1.0);
        // Micro-asperity rosin jitter operates inside the stick-slip loop so it excites string modes cleanly.
        const double grain = hiss * (0.012 + 0.24 * grit) * std::min(s.noise, 1.8) * (1.0 + 1.1 * bite);
        force *= 1.0 + 0.48 * grit * grit;
        if (lifted) {
            const double c = std::min(1.0, env / 0.3);
            force *= c * c;
        }
        strings[which].grip.v0Base = (0.018 * stringProfile.rosin) - 0.010 * grit;

        // Frequency-dependent damping in Hz (sample-rate independent) applied ONCE per period at nut/finger.
        const double fingerDarken = isOpen ? 1.18 : std::max(0.68, 0.96 - 0.011 * stopped);
        double nutCutHz = stringProfile.nutCutoffHz * fingerDarken * (0.85 + 0.32 * k.brightness + 0.14 * level);
        if (n.art == PONTICELLO) nutCutHz *= 1.35;
        else if (n.art == TASTO) nutCutHz *= 0.68;
        nutCutHz = std::clamp(nutCutHz, 2800.0, 0.42 * sr);
        const double poleNut = std::clamp(std::exp(-2.0 * PI * nutCutHz / sr), 0.03, 0.72);

        // Keep bridge reflection crisp (~21 kHz admittance rolloff, minimal loss per sub-period bounce).
        const double brCutHz = std::clamp(n.art == PONTICELLO ? 26000.0 : 21000.0, 8000.0, 0.46 * sr);
        const double poleBr = std::clamp(std::exp(-2.0 * PI * brCutHz / sr), 0.01, 0.35);
        const double gainBr = isOpen ? 0.9968 : 0.9958;

        // Subtle stiffness dispersion scales slightly on higher stopped positions.
        const double dispA = std::clamp(stringProfile.dispersion * (1.0 + 0.022 * stopped), -0.26, -0.02);

        // Exact phase-delay compensation across nut LP, allpass dispersion, and bridge LP.
        const double w = 2.0 * PI * f / sr;
        const double tauNut = std::atan2(poleNut * std::sin(w), 1.0 - poleNut * std::cos(w)) / w;
        const double tauBr  = std::atan2(poleBr  * std::sin(w), 1.0 - poleBr  * std::cos(w)) / w;
        const double tauAp  = (std::atan2(std::sin(w), dispA + std::cos(w))
                             - std::atan2(dispA * std::sin(w), 1.0 + dispA * std::cos(w))) / w;
        loop = std::max(6.0, sr / f - (tauNut + tauBr + tauAp));

        double hit = pluck ? pluckExcitation(n.art, n.vel, since * sr, loop, soft, noteTechnique) : 0.0;
        const double ring = pluck ? pluckRing(n.art, f, noteTechnique)
                                  : (isOpen ? std::min(0.9982, stringProfile.loopGain + 0.0038)
                                            : std::min(0.997, stringProfile.loopGain * (0.9965 + 0.0035 * s.ring)));
        const double sinceChange = changed ? double(t - changed) / sr : 1.0;
        if (fingerDrop && sinceChange < 0.002) hit += white * 0.0045 * level;
        lastBeta = beta;
        lastPoleBr = poleBr;
        lastPoleNut = poleNut;
        lastDisp = dispA;

        const double nutGain = (pluck || lifted) ? ring
                             : (sinceChange < 0.006 && !crossed ? ring * 0.96 : ring);
        double y = strings[which].run(loop, beta, poleNut, nutGain, poleBr, gainBr, dispA,
                                      speed, force, grain, hit, sr);
        if (ringing) {
            if (crossed) y *= 1.0 - 0.48 * std::exp(-sinceChange / 0.011);
            y += tail * strings[1 - which].run(ringLoop, lastBeta, lastPoleNut, isOpen ? 0.9975 : 0.994,
                                               lastPoleBr, 0.996, lastDisp, 0.0, 0.0, 0.0, 0.0, sr);
            tail *= tailFade;
            if (tail < 1e-5) ringing = false;
        }

        // Gentle articulation / brightness sheen filter (kept high so Body shapes the violin timbre).
        const double stringRegister = std::clamp((n.midi - 55.0) / 38.0, 0.0, 1.0);
        const double cut = std::clamp((8600.0 + 2800.0 * stringRegister
                                     + 2800.0 * k.brightness * (0.25 + 0.75 * level))
                                     * stringProfile.spectralCut * s.bright, 2200.0, 0.45 * sr);
        const double c = std::exp(-2.0 * PI * cut / sr);
        tone = (1.0 - c) * y + c * tone;
        y = tone;

        if (n.art == SORDINO) {
            const double muteCoeff = std::exp(-2.0 * PI * 1750.0 / sr);
            mute = (1.0 - muteCoeff) * y + muteCoeff * mute;
            y = 0.88 * mute;
        }
        if (n.art == COLLEGNO && since < 0.004)
            y += hiss * 0.14 * n.vel / 127.0;

        if (!pluck && strings[which].grip.slipping) {
            // Very subtle rosin slip shimmer only during active slip (no breathy steady hiss).
            air += 0.4 * ((white - hiss) - air);
            y += air * speed * (1.0 + bite) * (0.0007 + 0.005 * grit * grit)
               * s.noise * textureVariation;
        }

        y *= (0.35 + 0.65 * express) * (0.2 + 0.8 * k.expression) * (pluck ? 1.45 : 1.0)
           * std::min(1.0, double(total - t) / (0.03 * sr));

        pan += (n.pan - pan) * 0.002;
        const double angle = std::clamp(pan / 128.0, 0.0, 1.0) * PI * 0.5;
        const float l = float(y * std::cos(angle) * 1.414);
        const float rr = float(y * std::sin(angle) * 1.414);
        if (!live) {
            out[2 * t] += l;
            out[2 * t + 1] += rr;
            continue;
        }
        const int state = live->push(l, rr);
        if (state == 2) break;
        if (state == 1 && releaseAt < 0) { releaseAt = (long long)t; total = t + 2 * sr; }
        if (pluck && since > 2.5) break;
    }
}

}