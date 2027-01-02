// VIOLIN: its acoustic identity. Per-articulation values, thermal rosin bow/string friction,
// two-polarization passive bridge coupling, 2x oversampled string waveguide, cubic fractional delay,
// physical finger-slide & cross-string portamento mechanics, stiffness dispersion, and corpus radiativity.
// Playing techniques live in articulations/bowed_strings.h.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>
#include "../engine/instrument_api.h"
#include "../articulations/bowed_strings.h"

namespace wspo::violin {

const Style STYLE[15] = {
    {.038,.12,1,0,.6,0,1,1,1,.985},          // 0: SUSTAIN
    {.028,.10,1,0,.8,0,1,1,.8,.985},         // 1: LEGATO
    {.048,.14,1,0,1.25,0,1,1,1,.985},        // 2: VIBRATO (reserved)
    {.011,.092,.45,.55,0,0,1.08,1.12,1.45,.990}, // 3: STACCATO
    {.004,.05,.16,.85,0,0,1.02,1.18,2.10,.9935}, // 4: SPICCATO
    {.018,.055,.90,.35,.4,0,1.02,1.02,1.15,.986}, // 5: DETACHE
    {.009,.085,.82,.85,.85,0,1.16,1.14,1.65,.988}, // 6: MARCATO
    {.001,.02,0,0,0,0,1,.85,0,.995},         // 7: PIZZICATO
    {.075,.16,1,0,.55,0,.9,.35,.5,.982},     // 8: SORDINO
    {.022,.075,1,.2,0,0,1.05,1.06,1.9,.987}, // 9: TREMOLO (reserved / stroke)
    {.032,.08,1,0,0,0,1,1,1,.985},           // 10: TRILL
    {.008,.035,.96,.15,0,0,1.02,1.05,1.05,.986}, // 11: RUNS
    {.001,.02,0,0,0,0,1,1.2,0,.972},         // 12: COLLEGNO
    {.040,.10,1,0,.45,.065,0.92,2.05,2.2,.986}, // 13: PONTICELLO
    {.075,.14,1,0,.6,.28,.75,.38,.75,.985}   // 14: TASTO
};

constexpr double BODY_GAIN = 0.74, FORCE_LO = 0.055, HIGH_EASE = 0.20;
static_assert(sizeof(STYLE) / sizeof(STYLE[0]) == ART_COUNT - 1, "one style per playable articulation");
constexpr Technique VIOLIN_TECHNIQUE = {0.074, 0.115, 7.2, 8.0, 0.13, 0.06, 0.34, 1.3, 196, 3.2};

// Distinct physical open-string identities (G3, D4, A4, E5).
struct StringProfile {
    int openMidi;
    double nutCutoffHz, loopGain, dispersion, bowPressure, bowPosition, torsionShare, rosin, spectralCut;
};
constexpr StringProfile VIOLIN_STRINGS[4] = {
    { 55,  9400.0, 0.9922, -0.055, 1.060, 1.030, 0.200, 1.06, 0.92 }, // G3: wound, warm, higher torsion
    { 62, 11400.0, 0.9932, -0.075, 1.030, 1.015, 0.160, 1.03, 0.96 }, // D4: wound, lyrical middle-low register
    { 69, 13800.0, 0.9942, -0.105, 1.000, 1.000, 0.120, 1.00, 1.00 }, // A4: balanced reference string
    { 76, 16600.0, 0.9952, -0.165, 0.965, 0.975, 0.065, 0.96, 1.06 }  // E5: plain steel, crisp dispersion, bright, low torsion
};

inline int violinStringIndex(int midi) {
    int selected = midi > VIOLIN_STRINGS[3].openMidi ? 3 : 0;
    int smallestStop = 1000;
    for (int i = 0; i < 4; ++i) {
        const int stopped = midi - VIOLIN_STRINGS[i].openMidi;
        if (stopped >= 0 && stopped <= 24 && stopped < smallestStop) {
            selected = i;
            smallestStop = stopped;
        }
    }
    return selected;
}

inline std::vector<float> autoBend(int midi, int start, int len, int art, int bpm, float depth, float rate, int shape = 0) {
    return autoBend(STYLE, midi, start, len, art, bpm, depth, rate, 4.4, shape);
}

inline double fingerboardGlide(double from, double to, double u, double asymPow) {
    u = std::clamp(u, 0.0, 1.0);
    const double uWarp = std::pow(u, asymPow);
    const double s = smootherStep(uWarp);
    const double lFrom = std::pow(2.0, -from / 12.0);
    const double lTo   = std::pow(2.0, -to / 12.0);
    const double lNow  = lFrom + (lTo - lFrom) * s;
    return -12.0 * std::log2(lNow);
}

inline double fingerboardGlide(double from, double to, double u) {
    return fingerboardGlide(from, to, u, to > from ? 1.15 : 0.88);
}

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

inline std::vector<Mode> bodyModes(int ch, double r) {
    const double side = ch == 0 ? -1.0 : 1.0;
    std::vector<Mode> modes;
    Noise dirRand{0x9E3779B9u};

    auto add = [&](double f, double q, double gain) {
        if (f >= 0.45 * r) return;
        const double rVar = dirRand();
        const double dirWeight = f < 700.0
            ? (1.0 - side * 0.015)
            : (1.0 + side * 0.16 * rVar);
        modes.emplace_back(f, q, gain * dirWeight, r);
    };

    add(278.0, 11.5,  0.94); // A0
    add(402.0, 15.0,  0.16); // CBR
    add(468.0, 13.5,  0.88); // B1-
    add(548.0, 13.0,  1.08); // B1+

    add(685.0, 17.0,  0.23);
    add(795.0, 19.0,  0.19);
    add(920.0, 20.0,  0.22);
    add(1065.0, 21.0, 0.24);
    add(1225.0, 22.0, 0.26);

    add(1405.0, 24.0,  0.34);
    add(1575.0, 25.0,  0.36);
    add(1765.0, 26.0,  0.40);
    add(1955.0, 27.0,  0.44);
    add(2145.0, 28.0, -0.50);
    add(2330.0, 29.0, -0.56);
    add(2510.0, 29.0, -0.58);
    add(2695.0, 30.0, -0.54);
    add(2890.0, 31.0,  0.50);
    add(3120.0, 32.0,  0.46);
    add(3375.0, 33.0,  0.44);
    add(3665.0, 34.0,  0.40);
    add(3965.0, 35.0, -0.36);

    add(2460.0, 2.6,  0.24);
    add(3460.0, 3.2,  0.20);

    Noise hiRand{0x51A7u};
    for (double f = 4260.0; f < 12400.0 && f < 0.45 * r; f *= 1.115) {
        const double envelope = std::pow(4260.0 / f, 0.90);
        const double amp = (0.32 * envelope) * (0.84 + 0.32 * (hiRand() + 1.0) * 0.5);
        const double q = 28.0 + 13.0 * std::log2(f / 4260.0);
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
          bridgeDirectHp{ViolinHighPass(1900.0, 0.65, sr), ViolinHighPass(1900.0, 0.65, sr)},
          airCoeff(std::exp(-2.0 * PI * 13800.0 / sr)) {
        for (int i = 0; i < 4; ++i) {
            const double fOpen = midiHz(VIOLIN_STRINGS[i].openMidi);
            const double w = 2.0 * PI * fOpen / sr;
            const double phaseDelay = std::atan2(sympPole * std::sin(w), 1.0 - sympPole * std::cos(w)) / w;
            openLength[i] = sr / fOpen - phaseDelay;
        }
        for (int ch = 0; ch < 2; ++ch) {
            modes[ch] = bodyModes(ch, sr);
            contour[ch].emplace_back(920.0,  -1.45, 0.75, sr);
            contour[ch].emplace_back(2480.0,  0.40, 0.95, sr);
            contour[ch].emplace_back(6400.0, -0.45, 0.75, sr);
            contour[ch].emplace_back(9600.0, -1.45, 0.75, sr);
        }
    }

    void process(std::vector<float>& m) {
        for (size_t i = 0; i < m.size(); ++i) {
            const int c = int(i & 1);
            double x = m[i];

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

            const double bodyIn = subCut[c].run(x);
            double y = 0.0;
            for (auto& mode : modes[c]) y += mode.run(bodyIn);

            y += 0.056 * bridgeDirectHp[c].run(bodyIn);

            for (auto& band : contour[c]) y = band.run(y);
            airLp[c] = (1.0 - airCoeff) * y + airCoeff * airLp[c];
            m[i] = float(BODY_GAIN * airLp[c]);
        }
    }
};

struct Friction {
    bool slipping = false;
    double v0Base = 0.016;
    double temp = 0.0;

    void reset() { slipping = false; temp = 0.0; }

    void cool(double dt, double bowSpeed) {
        slipping = false;
        const double tauCool = 0.00016 / (1.0 + 3.5 * std::fabs(bowSpeed));
        temp *= std::exp(-dt / tauCool);
    }

    double run(double dv, double force, double bowSpeed, double musJitter, double dt) {
        const double musCold = std::clamp(1.22 * (1.0 + musJitter), 0.92, 1.48);
        const double mud = 0.34;
        const double mus = mud + (musCold - mud) / (1.0 + temp);
        const double v0 = std::max(0.006, v0Base + 0.08 * std::fabs(bowSpeed));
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
                const double aHeat = 1.0 - std::exp(-dt / 0.000045);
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

    void retune(double from, double to, double oldBrLen, double newBrLen) {
        const double fromNk = std::max(2.0, from - oldBrLen);
        const double toNk   = std::max(2.0, to - newBrLen);
        stretch(neck, fromNk, toNk);
        if (std::fabs(newBrLen - oldBrLen) > 0.25)
            stretch(bridge, std::max(1.0, oldBrLen), std::max(1.0, newBrLen));
        stretch(ortho, from, to);
        stretch(twistNeck, std::max(2.0, fromNk / 5.0), std::max(2.0, toNk / 5.0));
        stretch(twistBridge, std::max(2.0, oldBrLen / 5.0), std::max(2.0, newBrLen / 5.0));
    }

    double run(double loop, double beta, double poleNut, double gainNut,
               double poleBr, double gainBr, double dispA,
               double bow, double force, double grain, double musJitter,
               double hit, double fingerScrape, int ssr) {
        const double dt = 1.0 / ssr;
        const double inBrH = readDelay(bridge, std::max(1.0, loop * beta));
        const double inNkH = readDelay(neck, std::max(2.0, loop * (1.0 - beta)));
        const double inBrV = readDelay(ortho, std::max(2.0, loop));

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

        const double bowVLoss = force > 1e-6 ? 0.988 : 1.0;
        orthoLp = (1.0 - poleNut) * gainNut * bowVLoss * brReflV + poleNut * orthoLp;
        ortho.write(float(-orthoLp));

        lpNut = (1.0 - poleNut) * gainNut * inNkH + poleNut * lpNut;
        const double apOut = dispA * lpNut + apPrevIn - dispA * apState;
        apPrevIn = lpNut;
        apState = apOut;
        const double nutRefl = -apOut + fingerScrape;

        const double tbDelay = loop * beta / 5.0;
        const double tnDelay = loop * (1.0 - beta) / 5.0;
        const double tbMix = std::clamp((tbDelay - 1.2) / 0.8, 0.0, 1.0);
        const double tnMix = std::clamp((tnDelay - 1.2) / 0.8, 0.0, 1.0);
        const double tb = tbMix > 0.0 ? -0.78 * tbMix * readDelay(twistBridge, std::max(1.0, tbDelay)) : 0.0;
        const double tn = tnMix > 0.0 ? -0.78 * tnMix * readDelay(twistNeck, std::max(1.0, tnDelay)) : 0.0;

        double add = 0.0, twist = 0.0;
        if (force > 1e-6) {
            const double effForce = force * std::clamp(1.0 + grain, 0.58, 1.48);
            add = grip.run(bow - (brReflH + nutRefl + tb + tn), effForce, bow, musJitter, dt);
            twist = torsionShare * add;
            add *= (1.0 - torsionShare);
        } else {
            grip.cool(dt, bow);
        }

        neck.write(float(brReflH + add + hit));
        bridge.write(float(nutRefl + add + hit));
        twistNeck.write(float(tb + twist));
        twistBridge.write(float(tn + twist));

        const double rawForce = 0.5 * ((e1 - r1) + 0.22 * (e2 - r2));
        const double dcPole = std::exp(-2.0 * PI * 20.0 / ssr);
        const double y = rawForce - dcX + dcPole * dcY;
        dcX = rawForce;
        dcY = y;
        return y;
    }
};

struct Offline { int push(float, float) { return 0; } double expression() const { return -1; } };
template <class Live = Offline>
void phrase(std::vector<float>& out, int sr, const std::vector<N>& p, int bpm, const Params& k,
            const int* curve, int curveCount, Live* live = nullptr, std::vector<float>* trace = nullptr) {
    const int os = (sr < 72000) ? 2 : 1;
    const int ssr = sr * os;
    auto at = [&](int step) { return size_t((long long)step * sr * 15 / bpm); };
    size_t begin = at(p[0].start), total = at(p.back().start + p.back().len) + sr * 6 / 10, i = 0;
    String strings[2];
    int which = 0;
    int currentString = violinStringIndex(p[0].midi);
    Noise noise{uint32_t(p[0].midi * 7919 + p[0].start * 31 + 1)};

    double pitch = p[0].midi, prevRawPitch = pitch, pitchFrom = pitch, pitchTo = pitch;
    double departTarget = pitch, arriveStart = pitch;
    size_t pitchTransitionStart = begin, landingStart = begin;
    double pitchTransitionFrames = 0.0;
    double activeCrossAt = 0.42, transWarpPow = 1.0;
    bool crossPending = false, crossTriggered = false;
    int pendingTargetString = currentString;

    double level = -1, tone = 0, hiss = 0, drift = 0, microPitch = 0, jitterLp = 0, hairRipple = 0,
           rosinLp = 0, rosinHp = 0, woodLp = 0, woodHp = 0, slideScrapeLp = 0, slideScrapeHp = 0,
           airNoiseLp = 0, airNoiseHp = 0,
           loop = 0, ringLoop = 0, brLen = 0, pan = p[0].pan;
    bool ringing = false;
    int fingerAction = 0; // +1 = finger hammer-on, -1 = finger pull-off, 0 = none
    bool fingerImpulseOnNote = false;
    double tail = 0, tailFade = 1, prevSubY = 0,
           lastBeta = 0.14, lastBrLen = 0.0, lastPoleBr = 0.05, lastPoleNut = 0.18, lastDisp = -0.08, mute = 0;
    double prevTrillOffset = 0.0, trillHammerEnv = 0.0;
    size_t changed = 0, lastCrossAt = 0;
    bool crossed = false, ringWasOpen = true;

    double landingErrCents = 0.0, landingErrTau = 0.078;
    double dipCenterSec = 0.006, dipWidthSec = 0.014, dipDepthAmt = 0.085;
    double anticipEase = 0.0, crossCatchEnv = 0.0;

    const double microCoeff = 1.0 - std::exp(-2.0 * PI * 18.0 / sr);
    const double jitterCoeff = 1.0 - std::exp(-2.0 * PI * 240.0 / sr);
    const double rippleCoeff = 1.0 - std::exp(-2.0 * PI * 55.0 / sr);
    const double rosinLpCoeff = 1.0 - std::exp(-2.0 * PI * 6800.0 / sr);
    const double rosinHpCoeff = 1.0 - std::exp(-2.0 * PI * 650.0 / sr);
    const double woodLpCoeff  = 1.0 - std::exp(-2.0 * PI * 1350.0 / sr);
    const double woodHpCoeff  = 1.0 - std::exp(-2.0 * PI * 240.0 / sr);
    const double scrapeLpCoeff = 1.0 - std::exp(-2.0 * PI * 4200.0 / sr);
    const double scrapeHpCoeff = 1.0 - std::exp(-2.0 * PI * 900.0 / sr);
    const double airNoiseLpCoeff = 1.0 - std::exp(-2.0 * PI * 13000.0 / sr);
    const double airNoiseHpCoeff = 1.0 - std::exp(-2.0 * PI * 4200.0 / sr);
    const double brLenCoeff = 1.0 - std::exp(-2.0 * PI * 5.0 / sr);
    const double bendCenterCoeff = 1.0 - std::exp(-2.0 * PI * 1.6 / sr);
    // Fast rise (~1 ms) lets slide physics respond cleanly even during 22-35 ms run shifts.
    const double slideAttCoeff = 1.0 - std::exp(-2.0 * PI * 160.0 / sr);
    const double slideRelCoeff = 1.0 - std::exp(-2.0 * PI * 42.0 / sr);
    const double gestureCoeff = 1.0 - std::exp(-2.0 * PI * 24.0 / sr);
    const double anticipAttCoeff = 1.0 - std::exp(-2.0 * PI * 190.0 / sr);
    const double anticipRelCoeff = 1.0 - std::exp(-2.0 * PI * 75.0 / sr);
    const double crossCatchDecay = std::exp(-1.0 / (sr * 0.016));
    const double trillHammerDecay = std::exp(-1.0 / (sr * 0.0055));

    double bowSpeedVariation = 1.0, bowForceVariation = 1.0;
    double bowPositionVariation = 0.0, textureVariation = 1.0, contactVariation = 1.0;
    double targetBowSpeedVar = 1.0, targetBowForceVar = 1.0;
    double targetBowPosVar = 0.0, targetTexVar = 1.0;
    auto varyGesture = [&](const N& note, bool immediate) {
        const uint32_t seed = uint32_t(note.midi + 1) * 73856093u
                            ^ uint32_t(note.start + 1) * 19349663u
                            ^ uint32_t(note.track + 1) * 83492791u;
        Noise variation{seed};
        auto unit = [&]() { return 0.5 * (variation() + 1.0); };
        targetBowSpeedVar = 0.90 + 0.20 * unit();
        targetBowForceVar = 0.94 + 0.12 * unit();
        targetBowPosVar = (unit() - 0.5) * 0.010;
        targetTexVar = 0.95 + 0.10 * unit();
        contactVariation = 0.90 + 0.20 * unit();
        if (immediate) {
            bowSpeedVariation = targetBowSpeedVar;
            bowForceVariation = targetBowForceVar;
            bowPositionVariation = targetBowPosVar;
            textureVariation = targetTexVar;
        }
    };
    varyGesture(p[0], true);

    std::vector<std::vector<float>> curves;
    for (auto& n : p) {
        const bool vibrato = n.effect == EFFECT_VIBRATO && !isPlucked(n.art);
        const int bendArt = vibrato ? VIBRATO : n.art;
        const float bendDepth = vibrato ? k.vibratoDepth : 0.0f;
        curves.push_back(n.points ? std::vector<float>(n.bend, n.bend + 2 * n.points)
                                  : autoBend(n.midi, n.start, live ? 64 : n.len, bendArt,
                                             bpm, bendDepth, k.vibratoSpeed, vibrato ? n.vib : 0));
    }
    long long releaseAt = -1;
    double soft = 0;
    std::vector<std::pair<size_t, int>> expr;
    for (int c = 0; c + 2 < curveCount; c += 3)
        if (curve[c] == p[0].track) expr.push_back({at(curve[c + 1]), curve[c + 2]});
    size_t e = 0;
    double cents = curves[0][1], bend = cents, bendCenter = cents, prevBendCenter = cents, slideEnv = 0.0;
    double express = expr.empty() ? 1.0 : expr[0].second / 96.0;

    for (size_t t = begin; t < total && (live || trace || 2 * t + 1 < out.size()); ++t) {
        while (i + 1 < p.size() && t >= at(p[i + 1].start)) {
            ++i;
            const int jump = std::abs(p[i].midi - p[i - 1].midi);
            const int nextNaturalStr = violinStringIndex(p[i].midi);
            const bool diffStr = (nextNaturalStr != currentString);
            const int openOfCurr = VIOLIN_STRINGS[currentString].openMidi;
            const int maxSameStrStop = (p[i].art == RUNS) ? 8 : 13;
            const bool stayOnCurr = diffStr
                && p[i].midi >= openOfCurr
                && (p[i].midi - openOfCurr) <= maxSameStrStop
                && jump <= 8;

            crossed = diffStr && !stayOnCurr;
            const bool pitchChanged = (std::fabs(double(p[i].midi) - pitch) >= 0.25) || crossed;
            fingerAction = crossed ? 0 : (p[i].midi > p[i - 1].midi ? 1 : (p[i].midi < p[i - 1].midi ? -1 : 0));
            pitchFrom = pitch;
            pitchTo = p[i].midi;
            pitchTransitionStart = t;
            prevTrillOffset = 0.0;
            trillHammerEnv = 0.0;

            Noise transVary{uint32_t(p[i].midi + 3) * 2654435761u
                          ^ uint32_t(p[i].start + 7) * 2246822519u
                          ^ uint32_t(p[i].track + 11) * 3266489917u};
            auto transUnit = [&]() { return 0.5 * (transVary() + 1.0); };
            transWarpPow = (pitchTo > pitchFrom ? 1.15 : 0.88) * (0.84 + 0.32 * transUnit());

            const float glide = portamentoAmount(p[i - 1], p[i], bpm);
            if (!pitchChanged) {
                crossPending = false;
                crossTriggered = false;
                fingerImpulseOnNote = false;
                pitch = pitchTo;
                pitchTransitionFrames = 0.0;
                landingErrCents = 0.0;
                landingStart = t;
                dipCenterSec = 0.005 + 0.005 * transUnit();
                dipWidthSec = 0.012 + 0.008 * transUnit();
                dipDepthAmt = 0.085 + 0.035 * transUnit();
            } else if (cleanSlur(glide)) {
                crossPending = false;
                crossTriggered = false;
                fingerImpulseOnNote = (fingerAction != 0);
                ringWasOpen = std::fabs(pitchFrom - VIOLIN_STRINGS[currentString].openMidi) < 0.35;
                if (!trace && loop > 0) {
                    if (crossed) {
                        strings[1 - which] = strings[which];
                        ringLoop = loop;
                        ringing = true;
                        tail = ringWasOpen ? 0.82 : 0.62;
                        tailFade = std::exp(-1.0 / (ssr * (ringWasOpen ? 0.11 : 0.048)));
                        strings[which].clear();
                        currentString = nextNaturalStr;
                        lastCrossAt = t;
                        crossCatchEnv = 1.0;
                    } else {
                        const double newLoop = loop * std::pow(2.0, (pitch - pitchTo) / 12.0);
                        const double oldBr = brLen > 0.0 ? brLen : loop * lastBeta;
                        strings[which].retune(loop, newLoop, oldBr, oldBr);
                    }
                    changed = t;
                } else if (crossed) {
                    currentString = nextNaturalStr;
                    crossCatchEnv = 1.0;
                }
                pitch = pitchTo;
                pitchTransitionFrames = 0.0;
                landingStart = t;
                if (!isPlucked(p[i].art) && jump > 0) {
                    const double baseSpread = (p[i].art == RUNS ? 3.0 : 4.8) + std::min(7.0, 0.8 * jump) + (crossed ? 2.2 : 0.0);
                    const double dirBias = (p[i].midi > p[i - 1].midi) ? -0.22 : 0.05;
                    landingErrCents = std::clamp(baseSpread * (transVary() + dirBias) * (p[i].points > 0 ? 0.25 : 1.0), -13.0, 13.0);
                    landingErrTau = (p[i].art == RUNS ? 0.036 : 0.075) * (0.78 + 0.46 * transUnit());
                } else {
                    landingErrCents = 0.0;
                }
                dipCenterSec = 0.004 + 0.006 * transUnit();
                dipWidthSec = 0.010 + 0.010 * transUnit();
                dipDepthAmt = (p[i].art == RUNS ? 0.060 : 0.075) + (crossed ? 0.035 : 0.0) + 0.040 * transUnit();
            } else {
                double transSec = legatoTransitionTime(jump, glide, 0.86 + 0.30 * transUnit());
                const double noteDur = double(at(p[i].start + p[i].len) - at(p[i].start)) / sr;
                if (noteDur > 0.025) {
                    const double maxSec = (p[i].art == RUNS ? 0.52 : 0.78) * noteDur;
                    transSec = std::min(transSec, maxSec);
                }
                pitchTransitionFrames = transSec * sr;
                landingStart = pitchTransitionStart + size_t(0.82 * pitchTransitionFrames);
                fingerImpulseOnNote = !crossed && fingerAction != 0 && (p[i].art == RUNS || p[i].art == LEGATO);
                changed = t;
                if (!isPlucked(p[i].art) && jump > 0) {
                    const double baseSpread = (p[i].art == RUNS ? 3.2 : 5.2) + std::min(7.5, 0.85 * jump) + (crossed ? 2.5 : 0.0);
                    const double dirBias = (p[i].midi > p[i - 1].midi) ? -0.24 : 0.06;
                    landingErrCents = std::clamp(baseSpread * (transVary() + dirBias) * (p[i].points > 0 ? 0.25 : 1.0), -14.0, 14.0);
                    landingErrTau = (p[i].art == RUNS ? 0.036 : 0.080) * (0.78 + 0.48 * transUnit());
                } else {
                    landingErrCents = 0.0;
                }
                dipCenterSec = std::min(0.024, 0.46 * transSec) + 0.006 * transUnit();
                dipWidthSec = 0.010 + 0.012 * transUnit();
                dipDepthAmt = (p[i].art == RUNS ? 0.060 : 0.075) + (crossed ? 0.035 : 0.0) + 0.045 * transUnit();
                if (crossed) {
                    crossPending = true;
                    crossTriggered = false;
                    pendingTargetString = nextNaturalStr;
                    activeCrossAt = (p[i].art == RUNS && jump <= 3)
                        ? (0.20 + 0.11 * transUnit())
                        : (0.33 + 0.18 * transUnit());
                    const double dir = (pitchTo >= pitchFrom) ? 1.0 : -1.0;
                    const double openCurr = VIOLIN_STRINGS[currentString].openMidi;
                    const double openNext = VIOLIN_STRINGS[nextNaturalStr].openMidi;
                    const double reach = ((p[i].art == RUNS && jump <= 3) ? 0.22 : 0.36) * (0.82 + 0.36 * transUnit());
                    departTarget = std::clamp(pitchFrom + dir * std::min(5.0, reach * jump),
                                              openCurr, openCurr + 19.0);
                    arriveStart  = std::clamp(pitchTo - dir * std::min(4.5, reach * jump),
                                              openNext, openNext + 24.0);
                } else {
                    crossPending = false;
                    crossTriggered = false;
                }
            }
            varyGesture(p[i], isPlucked(p[i].art));
        }

        const N& n = p[i];
        const double since = double(t - at(n.start)) / sr;
        const double age = double(t - begin) / sr;
        const double dur = double(at(n.start + n.len) - at(n.start)) / sr;
        const bool pluck = isPlucked(n.art), last = i + 1 == p.size(), slurred = i > 0;

        if (!pluck && slurred) {
            bowSpeedVariation += gestureCoeff * (targetBowSpeedVar - bowSpeedVariation);
            bowForceVariation += gestureCoeff * (targetBowForceVar - bowForceVariation);
            bowPositionVariation += gestureCoeff * (targetBowPosVar - bowPositionVariation);
            textureVariation += gestureCoeff * (targetTexVar - textureVariation);
        } else {
            bowSpeedVariation = targetBowSpeedVar;
            bowForceVariation = targetBowForceVar;
            bowPositionVariation = targetBowPosVar;
            textureVariation = targetTexVar;
        }

        double targetAnticip = 0.0;
        if (i + 1 < p.size() && !pluck && !isPlucked(p[i + 1].art)) {
            const double untilNext = double((long long)at(p[i + 1].start) - (long long)t) / sr;
            const int nextJump = std::abs(p[i + 1].midi - n.midi);
            const double anticipSpan = 0.006 + 0.008 * std::min(1.0, nextJump / 12.0);
            if (untilNext > 0.0 && untilNext < anticipSpan && nextJump > 0)
                targetAnticip = 0.12 * (1.0 - untilNext / anticipSpan);
        }
        anticipEase += (targetAnticip > anticipEase ? anticipAttCoeff : anticipRelCoeff) * (targetAnticip - anticipEase);
        crossCatchEnv *= crossCatchDecay;

        Technique noteTechnique = VIOLIN_TECHNIQUE;
        noteTechnique.spiccatoContact *= contactVariation;
        noteTechnique.heldStaccato *= contactVariation;
        noteTechnique.tremoloHz *= contactVariation;
        noteTechnique.trillHz *= contactVariation;
        noteTechnique.pizzPoint *= contactVariation;
        noteTechnique.colLegnoPoint *= contactVariation;
        noteTechnique.pizzDecay *= textureVariation;
        noteTechnique.pluckLevel *= bowForceVariation;

        double trillNow = 0.0, trillHammerTap = 0.0;
        double portaActivity = 0.0;
        double arriveBlend = 1.0;
        if (pitchTransitionFrames > 0.0) {
            const double progress = std::clamp(double(t - pitchTransitionStart) / pitchTransitionFrames, 0.0, 1.0);
            arriveBlend = smootherStep(std::clamp((progress - 0.60) / 0.40, 0.0, 1.0));
            if (crossPending) {
                if (progress < activeCrossAt) {
                    const double u1 = progress / activeCrossAt;
                    pitch = fingerboardGlide(pitchFrom, departTarget, u1, transWarpPow);
                    portaActivity = std::sin(PI * std::clamp(u1, 0.0, 1.0)) * 0.85;
                } else {
                    if (!crossTriggered) {
                        crossTriggered = true;
                        ringWasOpen = std::fabs(pitchFrom - VIOLIN_STRINGS[currentString].openMidi) < 0.35;
                        if (!trace && loop > 0) {
                            strings[1 - which] = strings[which];
                            ringLoop = loop;
                            ringing = true;
                            tail = ringWasOpen ? 0.78 : 0.60;
                            tailFade = std::exp(-1.0 / (ssr * (ringWasOpen ? 0.095 : 0.048)));
                            strings[which].clear();
                        }
                        currentString = pendingTargetString;
                        lastCrossAt = t;
                        changed = t;
                        crossCatchEnv = 1.0;
                    }
                    const double u2 = (progress - activeCrossAt) / (1.0 - activeCrossAt);
                    pitch = fingerboardGlide(arriveStart, pitchTo, u2, transWarpPow);
                    portaActivity = std::sin(PI * std::clamp(u2, 0.0, 1.0));
                }
            } else {
                pitch = fingerboardGlide(pitchFrom, pitchTo, progress, transWarpPow);
                portaActivity = std::sin(PI * progress);
            }
            if (progress >= 1.0) {
                pitch = pitchTo;
                pitchTransitionFrames = 0.0;
                crossPending = false;
                arriveBlend = 1.0;
            }
        } else {
            trillNow = trillOffset(n.art, since, noteTechnique);
            pitch = n.midi + trillNow;
        }

        const double pitchMoveSpeed = std::fabs(pitch - prevRawPitch) * sr;
        prevRawPitch = pitch;
        const double slideSpeedGain = std::clamp(0.55 + pitchMoveSpeed / 45.0, 0.55, 2.15);

        const StringProfile& stringProfile = VIOLIN_STRINGS[currentString];
        const double stoppedCont = std::max(0.0, pitch - stringProfile.openMidi);
        const double openBlend = std::clamp(1.0 - stoppedCont / 0.35, 0.0, 1.0);
        strings[which].torsionShare = stringProfile.torsionShare;

        const double sinceArrive = (t > landingStart) ? double(t - landingStart) / sr : 0.0;
        const double humanIntonation = pluck ? 0.0
            : (landingErrCents * (1.0 - openBlend) * arriveBlend * std::exp(-sinceArrive / landingErrTau)) / 100.0;

        Style s = STYLE[n.art];
        s.bright *= textureVariation;
        s.noise *= textureVariation;
        if (s.beta > 0.0) s.beta = std::clamp(s.beta + bowPositionVariation, 0.015, 0.45);

        const double white = noise();
        const double white2 = noise();
        hiss += 0.35 * (white - hiss);
        drift += 0.0006 * (noise() - drift);
        microPitch += microCoeff * (noise() - microPitch);
        jitterLp += jitterCoeff * (white - jitterLp);
        hairRipple += rippleCoeff * (white2 - hairRipple);

        if (n.art == TRILL && pitchTransitionFrames <= 0.0) {
            const double trillVel = trillNow - prevTrillOffset;
            if (trillVel > 0.04) {
                trillHammerEnv = 1.0;
                trillHammerTap = white * 0.0045;
            } else {
                trillHammerEnv *= trillHammerDecay;
            }
            prevTrillOffset = trillNow;
        } else {
            trillHammerEnv = 0.0;
            prevTrillOffset = 0.0;
        }

        const double highNorm = std::clamp((pitch - 75.0) / 25.0, 0.0, 1.0);
        const double highPos = std::clamp((pitch - 76.0) / 20.0, 0.0, 1.0);

        const double length = dur > 0 ? dur : 1.0;
        if ((t & 31) == 0)
            cents = curveAt(curves[i].data(), int(curves[i].size() / 2),
                            live ? (since < 8 ? since : 4 + std::fmod(since - 4, 4.0)) / 8
                                 : std::min(1.0, since / length));
        bend += (cents - bend) * 0.004;

        bendCenter += bendCenterCoeff * (bend - bendCenter);
        const double bendCenterRate = std::fabs(bendCenter - prevBendCenter) * sr / 100.0;
        prevBendCenter = bendCenter;
        const double bendSlide = std::clamp((bendCenterRate - 0.8) / 7.5, 0.0, 1.0);
        const double targetSlide = std::max(portaActivity, bendSlide);
        slideEnv += (targetSlide > slideEnv ? slideAttCoeff : slideRelCoeff) * (targetSlide - slideEnv);

        const double vibRelax = 1.0 - 0.58 * slideEnv;
        const double effectiveBend = bendCenter + (bend - bendCenter) * vibRelax;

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
        const int strokeArt = n.effect == EFFECT_TREMOLO && !isPlucked(n.art) ? TREMOLO : n.art;
        const Stroke stroke = bowStroke(strokeArt, since, dur, noteTechnique);
        const double swell = phraseSwell(dur, since);
        const double dip = fingerChangeHuman(slurred, since, dipCenterSec, dipWidthSec, dipDepthAmt);
        const double rock = 1.0 + std::clamp(0.0018 * effectiveBend, -0.03, 0.03);
        const double slideSpeedEase = 1.0 - 0.18 * slideEnv;
        double speed = rock * (0.032 + 0.17 * level) * env * stroke.speed * swell * dip * slideSpeedEase
                     * (1.0 - anticipEase) * (1.0 - 0.10 * crossCatchEnv)
                     * (1.0 + 2.5 * drift) * bowSpeedVariation;
        speed *= bowReversal(strokeArt, since, noteTechnique);

        const double highBetaScale = n.art == PONTICELLO ? 1.0 : (1.0 + 0.30 * std::clamp((stoppedCont - 7.0) / 17.0, 0.0, 1.0));
        const double nomBeta = std::clamp(
            (s.beta > 0.0 ? s.beta : 0.105 + 0.155 * k.bowPosition + bowPositionVariation)
            * stringProfile.bowPosition * highBetaScale * (1.0 + std::clamp(4.0 * drift, -0.12, 0.12)),
            0.04, 0.38);

        const double forceEnv = (lifted || n.art == SPICCATO)
            ? env
            : std::max(env, std::min(1.0, (0.38 + 0.40 * s.accent) * (age < 0.025 ? 1.0 : 0.0)));
        const double fNom = 440.0 * std::pow(2.0, (pitch + humanIntonation + effectiveBend / 100.0 - 69.0) / 12.0);
        const double slideForceEase = 1.0 - 0.12 * slideEnv;
        double force = pluck ? 0.0
                             : (FORCE_LO + 0.60 * k.bowPressure) * s.press * stringProfile.bowPressure
                               * (0.032 + 0.17 * level) / (0.85 * nomBeta)
                               * forceEnv * stroke.force * slideForceEase
                               * (1.0 - 0.85 * anticipEase) * (1.0 - 0.16 * crossCatchEnv)
                               * bowForceVariation
                               * std::pow(std::min(1.0, 1100.0 / fNom), HIGH_EASE);

        const double bowPull = pluck ? 0.0 : 0.036 * std::clamp(force, 0.0, 1.2) * (0.20 + 0.80 * highPos);
        const double organicPitch = pluck ? 0.0
            : (0.016 * (0.25 + 0.75 * highPos) + 0.018 * slideEnv) * microPitch;
        const double tension = n.art == PIZZICATO ? (0.04 + 0.10 * n.vel / 127.0) * std::exp(-since / 0.032) : 0.0;
        const double f = 440.0 * std::pow(2.0, (pitch + humanIntonation + tension + bowPull + organicPitch + effectiveBend / 100.0 - 69.0) / 12.0);

        if (trace) {
            if ((t - begin) % 480 == 0 && t < at(p.back().start + p.back().len)) {
                trace->push_back(float(double(t) / sr));
                trace->push_back(float(pitch + humanIntonation + tension + effectiveBend / 100.0));
            }
            continue;
        }

        const double bite = (slurred ? 0.35 * std::exp(-since / 0.012) : (0.60 + s.accent) * std::exp(-age / 0.022))
                          + 0.24 * crossCatchEnv;
        const double grit = std::clamp((k.bowPressure - 0.52) * 2.08, 0.0, 1.0);
        force *= 1.0 + 0.48 * grit * grit;
        if (lifted) {
            const double liftWindow = (n.art == STACCATO || n.art == MARCATO) ? 0.55 : 0.35;
            const double c = std::min(1.0, env / liftWindow);
            force *= c * c;
        }
        strings[which].grip.v0Base = (0.016 * stringProfile.rosin) - 0.009 * grit;

        const double fingerDarken = 1.18 * openBlend
            + std::max(0.74, 0.98 - 0.009 * stoppedCont) * (1.0 - openBlend);
        double nutCutHz = stringProfile.nutCutoffHz * fingerDarken * (0.88 + 0.30 * k.brightness + 0.14 * level);
        if (n.art == PONTICELLO) nutCutHz *= 1.42;
        else if (n.art == TASTO) nutCutHz *= 0.68;
        nutCutHz *= 1.0 + 0.0022 * std::clamp(effectiveBend, -40.0, 40.0);
        // Stronger sliding-pad softening while moving fingers across the string.
        nutCutHz *= (1.0 - 0.42 * slideEnv) * (1.0 - 0.14 * trillHammerEnv - 0.04 * std::clamp(trillNow / 2.0, 0.0, 1.0));
        nutCutHz *= 1.0 + (0.06 * highNorm + 0.10 * slideEnv) * jitterLp;
        nutCutHz = std::clamp(nutCutHz, 2400.0, 0.44 * ssr);
        const double poleNut = std::clamp(std::exp(-2.0 * PI * nutCutHz / ssr), 0.03, 0.78);

        const double brCutHz = std::clamp(n.art == PONTICELLO ? 32000.0 : 24000.0, 10000.0, 0.46 * ssr);
        const double poleBr = std::clamp(std::exp(-2.0 * PI * brCutHz / ssr), 0.01, 0.35);
        const double gainBr = 0.9958 + 0.0010 * openBlend;

        const double dispA = std::clamp(stringProfile.dispersion * (1.0 + 0.045 * stoppedCont), -0.36, -0.02);

        const double w = 2.0 * PI * f / ssr;
        const double tauNut = std::atan2(poleNut * std::sin(w), 1.0 - poleNut * std::cos(w)) / w;
        const double tauBr  = std::atan2(poleBr  * std::sin(w), 1.0 - poleBr  * std::cos(w)) / w;
        const double tauAp  = (std::atan2(std::sin(w), dispA + std::cos(w))
                             - std::atan2(dispA * std::sin(w), 1.0 + dispA * std::cos(w))) / w;
        loop = std::max(10.0, ssr / f - (tauNut + tauBr + tauAp));

        const double targetBrLen = loop * nomBeta;
        if (brLen <= 0.0 || lastCrossAt == t) brLen = targetBrLen;
        else brLen += brLenCoeff * (targetBrLen - brLen);
        brLen = std::clamp(brLen, 1.5, 0.42 * loop);
        const double beta = std::clamp(brLen / loop, 0.035, 0.42);

        const double burst = white * (0.40 + 1.20 * std::fabs(white2)) * (1.0 + 0.35 * hairRipple);
        rosinLp += rosinLpCoeff * (burst - rosinLp);
        rosinHp += rosinHpCoeff * (rosinLp - rosinHp);
        const double rosinBand = rosinLp - rosinHp;

        woodLp += woodLpCoeff * (white2 - woodLp);
        woodHp += woodHpCoeff * (woodLp - woodHp);
        const double woodBand = woodLp - woodHp;

        slideScrapeLp += scrapeLpCoeff * (burst - slideScrapeLp);
        slideScrapeHp += scrapeHpCoeff * (slideScrapeLp - slideScrapeHp);
        const double slideScrapeBand = slideScrapeLp - slideScrapeHp;

        const double airSource = (0.65 * white2 + 0.35 * burst) * (1.0 + 0.30 * hairRipple);
        airNoiseLp += airNoiseLpCoeff * (airSource - airNoiseLp);
        airNoiseHp += airNoiseHpCoeff * (airNoiseLp - airNoiseHp);
        const double bowAirBand = airNoiseLp - airNoiseHp;

        const double bowAct = std::clamp(std::fabs(speed) / 0.13, 0.0, 1.5) * std::min(1.0, force / 0.04);
        const double airAct = std::clamp(std::fabs(speed) / 0.11, 0.0, 1.5) * std::min(1.0, force / 0.015);
        const double hit = pluck ? pluckExcitation(n.art, n.vel, since * sr, loop / os, soft, noteTechnique) : 0.0;
        const double spiccatoTap = (n.art == SPICCATO && since < 0.0045)
            ? white * 0.0085 * (0.4 + 0.6 * n.vel / 127.0) * std::sin(PI * since / 0.0045)
            : 0.0;
        const double hairIntoString = (!pluck && force > 1e-6)
            ? rosinBand * (0.0045 + 0.018 * highNorm + 0.025 * grit + 0.006 * crossCatchEnv) * bowAct * s.noise
            : 0.0;
        const double stringWoundScale = 1.35 - 0.18 * currentString;
        const double fingerScrape = (!pluck && slideEnv > 0.01)
            ? slideScrapeBand * (0.0135 * slideEnv * slideSpeedGain * stringWoundScale * std::min(1.0, bowAct + 0.25))
            : 0.0;

        const double highStopLoss = (1.0 - openBlend) * 0.0045 * std::clamp((stoppedCont - 8.0) / 16.0, 0.0, 1.0);
        const double openRing = std::min(0.9984, stringProfile.loopGain + 0.0038);
        const double stopRing = std::min(0.997, (stringProfile.loopGain - highStopLoss) * (0.9965 + 0.0035 * s.ring));
        const double ring = pluck ? pluckRing(n.art, f, noteTechnique)
                                  : (stopRing + (openRing - stopRing) * openBlend);

        const double sinceChange = changed ? double(t - changed) / sr : 1.0;
        const double sinceCross  = lastCrossAt ? double(t - lastCrossAt) / sr : 1.0;

        // Audible hammer-on (+1) and pull-off (-1) fingerboard transients during runs and slurs.
        double fingerHit = 0.0;
        if (!pluck && fingerImpulseOnNote && sinceChange < 0.004) {
            const double tapShape = std::sin(PI * sinceChange / 0.004);
            const double runBoost = (n.art == RUNS) ? 1.45 : 0.42;
            const double amp = (fingerAction > 0 ? 0.018 : 0.012) * runBoost * (0.35 + 0.65 * level);
            fingerHit = slideScrapeBand * amp * tapShape;
        }

        lastBeta = beta;
        lastBrLen = brLen;
        lastPoleBr = poleBr;
        lastPoleNut = poleNut;
        lastDisp = dispA;

        double nutGain = ring;
        if (!pluck && !lifted) {
            if (sinceChange < 0.008 && lastCrossAt != changed)
                nutGain *= (fingerAction > 0 ? 0.945 : 0.965);
            nutGain = std::max(0.91, nutGain - 0.015 * slideEnv - 0.012 * trillHammerEnv);
        }
        const double musJitter = (0.014 + 0.036 * highPos + 0.035 * bite + 0.028 * slideEnv)
                               * jitterLp * std::min(s.noise, 1.6);

        double subY0 = 0.0, subY1 = 0.0;
        for (int sub = 0; sub < os; ++sub) {
            const double whiteSub = (sub == 0) ? white : noise();
            const double grain = (0.7 * hiss + 0.3 * whiteSub)
                               * (0.018 + 0.055 * highPos + 0.24 * grit)
                               * std::min(s.noise, 1.8) * (1.0 + 1.1 * bite);
            double sy = strings[which].run(loop, beta, poleNut, nutGain, poleBr, gainBr, dispA,
                                           speed, force, grain, musJitter,
                                           (hit + spiccatoTap + trillHammerTap + fingerHit + hairIntoString) / os,
                                           fingerScrape / os, ssr);
            if (ringing) {
                if (lastCrossAt > 0 && sinceCross < 0.08)
                    sy *= 1.0 - 0.45 * std::exp(-sinceCross / 0.011);
                const double oldRingGain = ringWasOpen ? 0.995 : 0.976;
                sy += tail * strings[1 - which].run(ringLoop, lastBeta, lastPoleNut, oldRingGain,
                                                    lastPoleBr, 0.996, lastDisp, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, ssr);
                tail *= tailFade;
                if (tail < 1e-5) ringing = false;
            }
            if (sub == 0) subY0 = sy;
            else subY1 = sy;
        }
        double yString = (os == 2) ? (0.25 * prevSubY + 0.50 * subY0 + 0.25 * subY1) : subY0;
        if (os == 2) prevSubY = subY1;

        const double rawToneScale = std::pow(1.0 - 0.58 * highNorm, 2.0);
        const double tonePitchScale = pluck ? (0.48 + 0.52 * rawToneScale)
                                            : (n.art == PONTICELLO ? (0.22 + 0.78 * rawToneScale) : rawToneScale);

        const double stringRegister = std::clamp((pitch - 55.0) / 38.0, 0.0, 1.0);
        const double cut = std::clamp((12000.0 + 3600.0 * stringRegister
                                     + 2800.0 * k.brightness * (0.25 + 0.75 * level))
                                     * stringProfile.spectralCut * s.bright, 2400.0, 0.46 * sr);
        const double c = std::exp(-2.0 * PI * cut / sr);
        tone = (1.0 - c) * yString + c * tone;
        double y = tone * tonePitchScale;

        if (!pluck && force > 1e-6) {
            const double slipW = strings[which].grip.slipping ? 1.0 : 0.55;
            const double rosinGain = 0.0155 * (1.0 + 0.55 * highNorm + 1.5 * grit * grit + 0.35 * crossCatchEnv) * slipW;
            const double woodGain  = 0.028 * (1.0 + 0.45 * highNorm + 0.8 * bite);
            const double bowNoise = (rosinBand * rosinGain + woodBand * woodGain)
                                  * (1.0 + 0.75 * bite) * s.noise * bowAct * textureVariation;
            const double airArtScale = (n.art == TASTO) ? 1.25 : (n.art == SORDINO ? 0.50 : std::clamp(s.noise, 0.80, 1.45));
            const double airGain = 0.0052 * (1.0 + 0.25 * highNorm + 0.30 * bite) * airArtScale * airAct * textureVariation;
            y += bowNoise + bowAirBand * airGain
               + slideScrapeBand * (0.0105 * slideEnv * slideSpeedGain * stringWoundScale * bowAct);
        }

        if (n.art == SORDINO) {
            const double muteCoeff = std::exp(-2.0 * PI * 1750.0 / sr);
            mute = (1.0 - muteCoeff) * y + muteCoeff * mute;
            y = 0.88 * mute;
        }
        if (n.art == COLLEGNO && since < 0.004)
            y += hiss * 0.14 * n.vel / 127.0;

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

struct Engine final : ::wspo::Instrument {
    struct Wood final : ::wspo::Resonator {
        Body body;
        explicit Wood(int sr) : body(sr) {}
        void process(std::vector<float>& stereo) override { body.process(stereo); }
    };

    std::unique_ptr<::wspo::Resonator> resonator(int sr) const override {
        return std::make_unique<Wood>(sr);
    }

    void render(std::vector<float>& bus, int sr, const std::vector<N>& line, int bpm,
                const Params& k, const int* curve, int curveCount,
                std::vector<float>* trace = nullptr) const override {
        if (line.empty()) return;
        phrase(bus, sr, line, bpm, k, curve, curveCount,
               static_cast<Offline*>(nullptr), trace);
    }

    void perform(int sr, const std::vector<N>& line, const Params& k,
                 ::wspo::Sink& out) const override {
        if (line.empty()) return;
        std::vector<float> unused;
        phrase(unused, sr, line, 120, k, nullptr, 0, &out);
    }

    std::vector<float> autoBend(int midi, int start, int len, int art, int bpm,
                                float depth, float rate) const override {
        return violin::autoBend(midi, start, len, art, bpm, depth, rate);
    }
};

} // namespace wspo::violin

#define WSPO_INSTRUMENT_ID "violin"
#define WSPO_INSTRUMENT_NAME "Violin"
#define WSPO_INSTRUMENT_CATEGORY "Bowed strings"
#define WSPO_INSTRUMENT_LOW 55
#define WSPO_INSTRUMENT_HIGH 100
#define WSPO_INSTRUMENT_ENGINE ::wspo::violin::Engine