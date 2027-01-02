// CELLO: its acoustic identity. C2 upward, large resonant body, strong low-mid wood core (215-540 Hz),
// A0 near open C2 (~66.5 Hz), B1+ (~174.6 Hz) passive wolf-tone bridge coupling, Cello Bridge Hill (~960 Hz),
// longer bow speak, slower spiccato/tremolo/trill/vibrato, heavy C2/G2 inertia, 2x oversampled string waveguide,
// physical finger-slide & cross-string portamento mechanics, sympathetic C2/G2/D3/A3 resonance, and open air radiativity.
// Playing techniques live in articulations/bowed_strings.h.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>
#include "../engine/instrument_api.h"
#include "../articulations/bowed_strings.h"

namespace wspo::cello {

const Style STYLE[15] = {
    {.078,.17,1,0,.68,0,1.08,1.03,1.05,.989},     // 0: SUSTAIN (longer speak, rich cello weight, open clarity)
    {.055,.15,1,0,.85,0,1.05,1.04,.88,.989},      // 1: LEGATO
    {.095,.19,1,0,1.25,0,1.08,1.03,1.05,.989},    // 2: VIBRATO (reserved)
    {.018,.125,.50,.50,0,0,1.14,1.12,1.50,.992},  // 3: STACCATO (heavy detached bite, crisp wood ring)
    {.007,.072,.20,.80,0,0,1.08,1.16,2.05,.995},  // 4: SPICCATO (slower weighty bounce & resonant tail)
    {.034,.078,.90,.35,.45,0,1.06,1.06,1.20,.989},// 5: DETACHE
    {.018,.110,.82,.85,.82,0,1.22,1.14,1.70,.990},// 6: MARCATO
    {.001,.02,0,0,0,0,1,.98,0,.996},              // 7: PIZZICATO (deep, woody C2/G2 pluck with clear attack)
    {.115,.20,1,0,.58,0,.94,.38,.52,.986},        // 8: SORDINO
    {.040,.095,1,.2,0,0,1.10,1.08,1.90,.989},     // 9: TREMOLO (reserved / stroke)
    {.050,.10,1,0,0,0,1.04,1.04,1.05,.989},       // 10: TRILL
    {.016,.05,.96,.15,0,0,1.06,1.08,1.10,.989},   // 11: RUNS
    {.001,.02,0,0,0,0,1,1.20,0,.976},             // 12: COLLEGNO
    {.068,.12,1,0,.45,.075,0.96,2.02,2.15,.989},  // 13: PONTICELLO
    {.115,.18,1,0,.60,.28,.80,.42,.82,.989}       // 14: TASTO
};

constexpr double BODY_GAIN = 0.78, FORCE_LO = 0.064, HIGH_EASE = 0.22;
static_assert(sizeof(STYLE) / sizeof(STYLE[0]) == ART_COUNT - 1, "one style per playable articulation");
constexpr Technique CELLO_TECHNIQUE = {0.112, 0.155, 5.5, 6.2, 0.16, 0.075, 0.42, 2.25, 65.41, 2.5};

// Distinct physical open-string identities (C2, G2, D3, A3).
struct StringProfile {
    int openMidi;
    double nutCutoffHz, loopGain, dispersion, bowPressure, bowPosition, torsionShare, rosin, spectralCut, wolfKappa;
};
constexpr StringProfile CELLO_STRINGS[4] = {
    { 36,  7200.0, 0.9920, -0.036, 1.100, 1.025, 0.260, 1.11, 0.92, 0.018 }, // C2: massive wound core, defined upper harmonics
    { 43,  9000.0, 0.9930, -0.052, 1.055, 1.010, 0.210, 1.06, 0.96, 0.017 }, // G2: thick wound baritone, strong wolf coupling
    { 50, 11400.0, 0.9938, -0.080, 1.020, 0.992, 0.155, 1.02, 1.01, 0.012 }, // D3: warm woody core, clear projection
    { 57, 14200.0, 0.9946, -0.150, 0.980, 0.968, 0.095, 0.98, 1.07, 0.006 }  // A3: singing solo steel-core tenor string
};

inline int celloStringIndex(int midi) {
    int selected = midi > CELLO_STRINGS[3].openMidi ? 3 : 0;
    int smallestStop = 1000;
    for (int i = 0; i < 4; ++i) {
        const int stopped = midi - CELLO_STRINGS[i].openMidi;
        if (stopped >= 0 && stopped <= 27 && stopped < smallestStop) {
            selected = i;
            smallestStop = stopped;
        }
    }
    return selected;
}

inline std::vector<float> autoBend(int midi, int start, int len, int art, int bpm, float depth, float rate, int shape = 0) {
    // Cello vibrato is naturally slower and warmer (~3.95-4.9 Hz) than violin/viola.
    const float celloRate = std::max(0.0f, rate * 0.45f);
    return autoBend(STYLE, midi, start, len, art, bpm, depth, celloRate, 3.95, 4.4, shape);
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

// Violoncello corpus & bridge radiativity model.
// Phase-coherent modal polarities and raised stereo divergence floor (680 Hz) preserve full
// low/mid solidity without L/R phase cancellation, while A0 (~66.5 Hz), B1+ (~174.6 Hz),
// wood core (215-542 Hz), Cello Bridge Hill (~960 Hz), and airy upper modes (2.55-12.4 kHz) radiate cleanly.
inline std::vector<Mode> bodyModes(int ch, double r) {
    const double side = ch == 0 ? -1.0 : 1.0;
    std::vector<Mode> modes;
    Noise dirRand{0x4D2A8E71u};

    auto add = [&](double f, double q, double gain) {
        if (f >= 0.45 * r) return;
        const double rVar = dirRand();
        const double dirWeight = f < 680.0
            ? (1.0 - side * 0.012)
            : (1.0 + side * 0.095 * rVar);
        modes.emplace_back(f, q, gain * dirWeight, r);
    };

    // Region A (60-190 Hz): Large-body signature modes.
    add(66.5,  8.5,   0.98); // A0: Helmholtz f-hole cavity mode (~C2)
    add(116.0, 12.0,  0.20); // CBR: weak mechanical mode in A0/B1- valley
    add(138.0, 11.0,  0.96); // B1-: lower corpus bending/breathing mode
    add(174.6, 12.5,  1.22); // B1+: strong main corpus mode & wolf resonance (~F3)

    // Region B (210-560 Hz): Strong cello low-mid wood resonance.
    add(215.0, 14.0,  0.50);
    add(262.0, 15.0,  0.48);
    add(318.0, 16.0, -0.44);
    add(382.0, 17.5, -0.46);
    add(456.0, 18.5,  0.44);
    add(542.0, 19.5,  0.40);

    // Region C (630-1920 Hz): Vocal baritone/tenor projection aligned in phase with Cello Bridge Hill (~960 Hz).
    add(635.0,  20.5,  0.40);
    add(745.0,  21.5,  0.44);
    add(865.0,  22.5,  0.48);
    add(995.0,  23.0,  0.50);
    add(1135.0, 24.0,  0.46);
    add(1290.0, 25.0, -0.42);
    add(1465.0, 26.0, -0.40);
    add(1660.0, 27.0,  0.36);
    add(1870.0, 28.0,  0.32);

    // Broad Cello Bridge Hill (~960 Hz) & upper bridge clarity (~2320 Hz), matching local mode polarity.
    add(960.0,  2.2,  0.30);
    add(2320.0, 2.6,  0.20);

    // Region D (2550-12400 Hz): Crisp bow attack definition and open rosin air.
    Noise hiRand{0x8A3Du};
    for (double f = 2550.0; f < 12400.0 && f < 0.45 * r; f *= 1.13) {
        const double envelope = std::pow(2550.0 / f, 0.84);
        const double amp = (0.28 * envelope) * (0.84 + 0.32 * (hiRand() + 1.0) * 0.5);
        const double q = 23.0 + 11.0 * std::log2(f / 2550.0);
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
        : sympDcCoeff(1.0 - std::exp(-2.0 * PI * 38.0 / sr)),
          sympPole(std::exp(-2.0 * PI * 2400.0 / sr)),
          subCut{ViolinHighPass(48.0, 0.707, sr), ViolinHighPass(48.0, 0.707, sr)},
          // Above 3.6 kHz avoids midrange modal comb cancellation while radiating silky bow-hair air.
          bridgeDirectHp{ViolinHighPass(3600.0, 0.65, sr), ViolinHighPass(3600.0, 0.65, sr)},
          airCoeff(std::exp(-2.0 * PI * 13800.0 / sr)) {
        for (int i = 0; i < 4; ++i) {
            const double fOpen = midiHz(CELLO_STRINGS[i].openMidi);
            const double w = 2.0 * PI * fOpen / sr;
            const double phaseDelay = std::atan2(sympPole * std::sin(w), 1.0 - sympPole * std::cos(w)) / w;
            openLength[i] = sr / fOpen - phaseDelay;
        }
        for (int ch = 0; ch < 2; ++ch) {
            modes[ch] = bodyModes(ch, sr);
            contour[ch].emplace_back(285.0,   0.30, 0.68, sr);
            contour[ch].emplace_back(980.0,   0.55, 0.78, sr);
            contour[ch].emplace_back(2750.0,  0.35, 0.70, sr);
            contour[ch].emplace_back(8400.0,  1.45, 0.66, sr);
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
                soft[c][j] = (1.0 - sympPole) * 0.9912 * d + sympPole * soft[c][j];
                open[c][j].write(float(0.0008 * sx + soft[c][j]));
                ring += d;
            }
            x += 0.32 * ring;

            const double bodyIn = subCut[c].run(x);
            double y = 0.0;
            for (auto& mode : modes[c]) y += mode.run(bodyIn);

            y += 0.092 * bridgeDirectHp[c].run(bodyIn);

            for (auto& band : contour[c]) y = band.run(y);
            airLp[c] = (1.0 - airCoeff) * y + airCoeff * airLp[c];
            m[i] = float(BODY_GAIN * airLp[c]);
        }
    }
};

// Strictly passive 2nd-order bilinear bridge admittance resonator representing the B1+ wolf mode (~174.6 Hz).
// Satisfies Re{H(e^jw)} == |H(e^jw)|^2, so reflection (1 - 2*kappa*H) is unconditionally passive for kappa in [0, 1].
struct WolfMode {
    double b0 = 0.0, a1 = 0.0, a2 = 0.0;
    double x1 = 0.0, x2 = 0.0, y1 = 0.0, y2 = 0.0;
    int cachedSsr = 0;

    void reset() { x1 = x2 = y1 = y2 = 0.0; }

    void ensure(int ssr) {
        if (cachedSsr == ssr) return;
        cachedSsr = ssr;
        constexpr double f0 = 174.61; // F3 B1+ wolf center
        constexpr double q  = 15.0;
        const double k = std::tan(PI * f0 / ssr);
        const double norm = 1.0 / (1.0 + k / q + k * k);
        b0 = (k / q) * norm;
        a1 = 2.0 * (k * k - 1.0) * norm;
        a2 = (1.0 - k / q + k * k) * norm;
        reset();
    }

    double run(double x, int ssr) {
        ensure(ssr);
        const double y = b0 * (x - x2) - a1 * y1 - a2 * y2;
        x2 = x1; x1 = x;
        y2 = y1; y1 = y;
        return y;
    }
};

struct Friction {
    bool slipping = false;
    double v0Base = 0.018;
    double temp = 0.0;

    void reset() { slipping = false; temp = 0.0; }

    void cool(double dt, double bowSpeed) {
        slipping = false;
        const double tauCool = 0.00022 / (1.0 + 3.0 * std::fabs(bowSpeed));
        temp *= std::exp(-dt / tauCool);
    }

    double run(double dv, double force, double bowSpeed, double musJitter, double dt) {
        const double musCold = std::clamp(1.25 * (1.0 + musJitter), 0.92, 1.50);
        const double mud = 0.34;
        const double mus = mud + (musCold - mud) / (1.0 + temp);
        const double v0 = std::max(0.006, v0Base + 0.088 * std::fabs(bowSpeed));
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
                const double aHeat = 1.0 - std::exp(-dt / 0.000055);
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
    double apStateV = 0.0, apPrevInV = 0.0;
    double dcX = 0.0, dcY = 0.0;
    double torsionShare = 0.155;
    WolfMode wolf;
    Friction grip;

    void clear() {
        neck = Delay{}; bridge = Delay{}; ortho = Delay{};
        twistNeck = Delay{}; twistBridge = Delay{};
        lpNut = lpBrH = lpBrV = orthoLp = 0.0;
        apState = apPrevIn = apStateV = apPrevInV = dcX = dcY = 0.0;
        wolf.reset();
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
               double poleBr, double gainBr, double dispA, double wolfKappa,
               double bow, double force, double grain, double musJitter,
               double hit, double fingerScrape, int ssr) {
        const double dt = 1.0 / ssr;
        const double inBrH = readDelay(bridge, std::max(1.0, loop * beta));
        const double inNkH = readDelay(neck, std::max(2.0, loop * (1.0 - beta)));
        const double inBrV = readDelay(ortho, std::max(2.0, loop));

        constexpr double cosT = 0.906, sinT = 0.423;
        const double e1 =  cosT * inBrH + sinT * inBrV;
        const double e2 = -sinT * inBrH + cosT * inBrV;

        const double poleBr2 = std::min(0.46, poleBr + 0.075);
        const double gainBr2 = gainBr * 0.986;
        lpBrH = (1.0 - poleBr)  * gainBr  * e1 + poleBr  * lpBrH;
        lpBrV = (1.0 - poleBr2) * gainBr2 * e2 + poleBr2 * lpBrV;

        // Coupled wolf-tone bridge admittance around B1+ (~174.6 Hz).
        const double wolfCoupled = wolf.run(lpBrH, ssr);
        const double r1 = -(lpBrH - 2.0 * wolfKappa * wolfCoupled);
        const double r2 = -lpBrV;

        const double brReflH = cosT * r1 - sinT * r2;
        const double brReflV = sinT * r1 + cosT * r2;

        // Match bending dispersion on vertical polarization so H and V stay phase-coherent.
        const double bowVLoss = force > 1e-6 ? 0.986 : 1.0;
        orthoLp = (1.0 - poleNut) * gainNut * bowVLoss * brReflV + poleNut * orthoLp;
        const double apOutV = dispA * orthoLp + apPrevInV - dispA * apStateV;
        apPrevInV = orthoLp;
        apStateV = apOutV;
        ortho.write(float(-apOutV));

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

        const double rawForce = 0.5 * ((e1 - r1) + 0.24 * (e2 - r2));
        const double dcPole = std::exp(-2.0 * PI * 14.0 / ssr);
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
    size_t begin = at(p[0].start), total = at(p.back().start + p.back().len) + sr * 7 / 10, i = 0;
    String strings[2];
    int which = 0;
    int currentString = celloStringIndex(p[0].midi);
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
    int fingerAction = 0;
    bool fingerImpulseOnNote = false;
    double tail = 0, tailFade = 1, prevSubY = 0,
           lastBeta = 0.145, lastBrLen = 0.0, lastPoleBr = 0.05, lastPoleNut = 0.22, lastDisp = -0.06, lastWolf = 0.008, mute = 0;
    double prevTrillOffset = 0.0, trillHammerEnv = 0.0;
    size_t changed = 0, lastCrossAt = 0;
    bool crossed = false, ringWasOpen = true;

    double landingErrCents = 0.0, landingErrTau = 0.095;
    double dipCenterSec = 0.009, dipWidthSec = 0.017, dipDepthAmt = 0.090;
    double anticipEase = 0.0, crossCatchEnv = 0.0;

    const double microCoeff = 1.0 - std::exp(-2.0 * PI * 14.0 / sr);
    const double jitterCoeff = 1.0 - std::exp(-2.0 * PI * 180.0 / sr);
    const double rippleCoeff = 1.0 - std::exp(-2.0 * PI * 42.0 / sr);
    const double rosinLpCoeff = 1.0 - std::exp(-2.0 * PI * 8400.0 / sr);
    const double rosinHpCoeff = 1.0 - std::exp(-2.0 * PI * 650.0 / sr);
    const double woodLpCoeff  = 1.0 - std::exp(-2.0 * PI * 900.0 / sr);
    const double woodHpCoeff  = 1.0 - std::exp(-2.0 * PI * 110.0 / sr);
    const double scrapeLpCoeff = 1.0 - std::exp(-2.0 * PI * 3600.0 / sr);
    const double scrapeHpCoeff = 1.0 - std::exp(-2.0 * PI * 650.0 / sr);
    const double airNoiseLpCoeff = 1.0 - std::exp(-2.0 * PI * 13400.0 / sr);
    const double airNoiseHpCoeff = 1.0 - std::exp(-2.0 * PI * 3500.0 / sr);
    const double brLenCoeff = 1.0 - std::exp(-2.0 * PI * 18.0 / sr);
    const double bendCenterCoeff = 1.0 - std::exp(-2.0 * PI * 1.5 / sr);
    const double slideAttCoeff = 1.0 - std::exp(-2.0 * PI * 150.0 / sr);
    const double slideRelCoeff = 1.0 - std::exp(-2.0 * PI * 38.0 / sr);
    const double gestureCoeff = 1.0 - std::exp(-2.0 * PI * 20.0 / sr);
    const double anticipAttCoeff = 1.0 - std::exp(-2.0 * PI * 165.0 / sr);
    const double anticipRelCoeff = 1.0 - std::exp(-2.0 * PI * 65.0 / sr);
    const double crossCatchDecay = std::exp(-1.0 / (sr * 0.019));
    const double trillHammerDecay = std::exp(-1.0 / (sr * 0.0075));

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
            const int nextNaturalStr = celloStringIndex(p[i].midi);
            const bool diffStr = (nextNaturalStr != currentString);
            const int openOfCurr = CELLO_STRINGS[currentString].openMidi;
            const int maxSameStrStop = (p[i].art == RUNS) ? 7 : 11;
            const bool stayOnCurr = diffStr
                && p[i].midi >= openOfCurr
                && (p[i].midi - openOfCurr) <= maxSameStrStop
                && jump <= 7;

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
                dipCenterSec = 0.006 + 0.006 * transUnit();
                dipWidthSec = 0.013 + 0.009 * transUnit();
                dipDepthAmt = 0.088 + 0.035 * transUnit();
            } else if (cleanSlur(glide)) {
                crossPending = false;
                crossTriggered = false;
                fingerImpulseOnNote = (fingerAction != 0);
                ringWasOpen = std::fabs(pitchFrom - CELLO_STRINGS[currentString].openMidi) < 0.35;
                if (!trace && loop > 0) {
                    if (crossed) {
                        strings[1 - which] = strings[which];
                        ringLoop = loop;
                        ringing = true;
                        tail = ringWasOpen ? 0.86 : 0.64;
                        tailFade = std::exp(-1.0 / (ssr * (ringWasOpen ? 0.14 : 0.056)));
                        strings[which].clear();
                        currentString = nextNaturalStr;
                        lastCrossAt = t;
                        crossCatchEnv = 1.0;
                    } else {
                        const double newLoop = loop * std::pow(2.0, (pitch - pitchTo) / 12.0);
                        const double oldBr = brLen > 0.0 ? brLen : loop * lastBeta;
                        const double newBr = newLoop * lastBeta;
                        strings[which].retune(loop, newLoop, oldBr, newBr);
                        brLen = newBr;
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
                    const double baseSpread = (p[i].art == RUNS ? 3.2 : 5.2) + std::min(7.5, 0.8 * jump) + (crossed ? 2.4 : 0.0);
                    const double dirBias = (p[i].midi > p[i - 1].midi) ? -0.24 : 0.05;
                    landingErrCents = std::clamp(baseSpread * (transVary() + dirBias) * (p[i].points > 0 ? 0.25 : 1.0), -14.0, 14.0);
                    landingErrTau = (p[i].art == RUNS ? 0.044 : 0.092) * (0.78 + 0.46 * transUnit());
                } else {
                    landingErrCents = 0.0;
                }
                dipCenterSec = 0.005 + 0.007 * transUnit();
                dipWidthSec = 0.012 + 0.011 * transUnit();
                dipDepthAmt = (p[i].art == RUNS ? 0.062 : 0.080) + (crossed ? 0.038 : 0.0) + 0.040 * transUnit();
            } else {
                // Long cello fingerboard requires a more deliberate hand shift.
                double transSec = legatoTransitionTime(jump, glide, 1.04 + 0.30 * transUnit());
                const double noteDur = double(at(p[i].start + p[i].len) - at(p[i].start)) / sr;
                if (noteDur > 0.025) {
                    const double maxSec = (p[i].art == RUNS ? 0.54 : 0.78) * noteDur;
                    transSec = std::min(transSec, maxSec);
                }
                pitchTransitionFrames = transSec * sr;
                landingStart = pitchTransitionStart + size_t(0.82 * pitchTransitionFrames);
                fingerImpulseOnNote = !crossed && fingerAction != 0 && (p[i].art == RUNS || p[i].art == LEGATO);
                changed = t;
                if (!isPlucked(p[i].art) && jump > 0) {
                    const double baseSpread = (p[i].art == RUNS ? 3.5 : 5.6) + std::min(8.0, 0.85 * jump) + (crossed ? 2.6 : 0.0);
                    const double dirBias = (p[i].midi > p[i - 1].midi) ? -0.25 : 0.06;
                    landingErrCents = std::clamp(baseSpread * (transVary() + dirBias) * (p[i].points > 0 ? 0.25 : 1.0), -14.5, 14.5);
                    landingErrTau = (p[i].art == RUNS ? 0.044 : 0.096) * (0.78 + 0.48 * transUnit());
                } else {
                    landingErrCents = 0.0;
                }
                dipCenterSec = std::min(0.028, 0.46 * transSec) + 0.007 * transUnit();
                dipWidthSec = 0.012 + 0.013 * transUnit();
                dipDepthAmt = (p[i].art == RUNS ? 0.062 : 0.082) + (crossed ? 0.038 : 0.0) + 0.045 * transUnit();
                if (crossed) {
                    crossPending = true;
                    crossTriggered = false;
                    pendingTargetString = nextNaturalStr;
                    activeCrossAt = (p[i].art == RUNS && jump <= 3)
                        ? (0.21 + 0.11 * transUnit())
                        : (0.34 + 0.18 * transUnit());
                    const double dir = (pitchTo >= pitchFrom) ? 1.0 : -1.0;
                    const double openCurr = CELLO_STRINGS[currentString].openMidi;
                    const double openNext = CELLO_STRINGS[nextNaturalStr].openMidi;
                    const double reach = ((p[i].art == RUNS && jump <= 3) ? 0.22 : 0.36) * (0.82 + 0.36 * transUnit());
                    departTarget = std::clamp(pitchFrom + dir * std::min(5.0, reach * jump),
                                              openCurr, openCurr + 18.0);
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
            const double anticipSpan = 0.008 + 0.010 * std::min(1.0, nextJump / 12.0);
            if (untilNext > 0.0 && untilNext < anticipSpan && nextJump > 0)
                targetAnticip = 0.12 * (1.0 - untilNext / anticipSpan);
        }
        anticipEase += (targetAnticip > anticipEase ? anticipAttCoeff : anticipRelCoeff) * (targetAnticip - anticipEase);
        crossCatchEnv *= crossCatchDecay;

        Technique noteTechnique = CELLO_TECHNIQUE;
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
                        ringWasOpen = std::fabs(pitchFrom - CELLO_STRINGS[currentString].openMidi) < 0.35;
                        if (!trace && loop > 0) {
                            strings[1 - which] = strings[which];
                            ringLoop = loop;
                            ringing = true;
                            tail = ringWasOpen ? 0.82 : 0.62;
                            tailFade = std::exp(-1.0 / (ssr * (ringWasOpen ? 0.12 : 0.054)));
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
        const double slideSpeedGain = std::clamp(0.55 + pitchMoveSpeed / 42.0, 0.55, 2.20);

        const StringProfile& stringProfile = CELLO_STRINGS[currentString];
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
                trillHammerTap = white * 0.0056;
            } else {
                trillHammerEnv *= trillHammerDecay;
            }
            prevTrillOffset = trillNow;
        } else {
            trillHammerEnv = 0.0;
            prevTrillOffset = 0.0;
        }

        // Heavy C2 string inertia (C2=36 -> G2=43) and high thumb-position taper above D5 (73 -> 84).
        const double cWeight = std::clamp((43.0 - pitch) / 7.0, 0.0, 1.0);
        const double highNorm = std::clamp((pitch - 73.0) / 14.0, 0.0, 1.0);
        const double highPos = std::clamp((pitch - 69.0) / 16.0, 0.0, 1.0);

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
        level = level < 0 ? want : level + (want - level) * (1.0 - std::exp(-1.0 / (sr * 0.078)));

        const double stopAt = bowStopTime(n.art, s, dur, live != nullptr, releaseAt >= 0,
                                          double(releaseAt - (long long)at(n.start)) / sr, noteTechnique);
        const bool lifted = last && since > stopAt;
        // Heavy C2/G2 strings speak with deeper inertia under initial bow grip.
        const double startAtt = STYLE[p[0].art].att * (1.0 + 0.40 * cWeight);
        const double env = bowEnvelope(n.art, s, startAtt, n.vel, age, since, stopAt, lifted, noteTechnique);
        const int strokeArt = n.effect == EFFECT_TREMOLO && !isPlucked(n.art) ? TREMOLO : n.art;
        const Stroke stroke = bowStroke(strokeArt, since, dur, noteTechnique);
        const double swell = phraseSwell(dur, since);
        const double dip = fingerChangeHuman(slurred, since, dipCenterSec, dipWidthSec, dipDepthAmt);
        const double rock = 1.0 + std::clamp(0.0018 * effectiveBend, -0.03, 0.03);
        const double slideSpeedEase = 1.0 - 0.18 * slideEnv;
        double speed = rock * (0.030 + 0.160 * level) * env * stroke.speed * swell * dip * slideSpeedEase
                     * (1.0 - anticipEase) * (1.0 - 0.10 * crossCatchEnv)
                     * (1.0 + 2.5 * drift) * bowSpeedVariation;
        speed *= bowReversal(strokeArt, since, noteTechnique);

        const double highBetaScale = n.art == PONTICELLO ? 1.0 : (1.0 + 0.25 * std::clamp((stoppedCont - 7.0) / 17.0, 0.0, 1.0));
        const double nomBeta = std::clamp(
            (s.beta > 0.0 ? s.beta : 0.100 + 0.150 * k.bowPosition + bowPositionVariation)
            * stringProfile.bowPosition * highBetaScale * (1.0 + std::clamp(4.0 * drift, -0.12, 0.12)),
            0.04, 0.38);

        const double fNom = 440.0 * std::pow(2.0, (pitch + humanIntonation + effectiveBend / 100.0 - 69.0) / 12.0);
        const double loopEst = std::max(10.0, ssr / fNom);
        const double targetBrLen = loopEst * nomBeta;
        if (brLen <= 0.0 || lastCrossAt == t) brLen = targetBrLen;
        else brLen += brLenCoeff * (targetBrLen - brLen);
        brLen = std::clamp(brLen, std::max(1.5, 0.78 * targetBrLen), std::min(0.42 * loopEst, 1.28 * targetBrLen));
        const double beta = std::clamp(brLen / loopEst, 0.04, 0.42);

        const double catchBoost = (0.42 + 0.38 * s.accent) * std::exp(-age / 0.040);
        const double forceEnv = (lifted || n.art == SPICCATO) ? env : std::max(env, catchBoost);
        const double slideForceEase = 1.0 - 0.12 * slideEnv;
        double force = pluck ? 0.0
                             : (FORCE_LO + 0.64 * k.bowPressure) * s.press * stringProfile.bowPressure
                               * (0.030 + 0.160 * level) / (0.85 * beta)
                               * forceEnv * stroke.force * slideForceEase
                               * (1.0 - 0.85 * anticipEase) * (1.0 - 0.16 * crossCatchEnv)
                               * bowForceVariation * (1.0 + 0.10 * cWeight)
                               * std::pow(std::min(1.0, 620.0 / fNom), HIGH_EASE);

        if (!pluck && !lifted && env > 0.06 && n.art != STACCATO && n.art != TASTO) {
            // Keep resting strokes above Schelleng F_min so C2/G2 stay locked on fundamental f0.
            force = std::max(force, 0.140 * std::fabs(speed) / (0.85 * beta) * env);
        }

        const double bowPull = pluck ? 0.0 : 0.032 * std::clamp(force, 0.0, 1.2) * (0.20 + 0.80 * highPos);
        const double organicPitch = pluck ? 0.0
            : (0.015 * (0.25 + 0.75 * highPos) + 0.018 * slideEnv) * microPitch;
        const double tension = n.art == PIZZICATO ? (0.04 + 0.12 * n.vel / 127.0) * std::exp(-since / 0.045) : 0.0;
        const double f = 440.0 * std::pow(2.0, (pitch + humanIntonation + tension + bowPull + organicPitch + effectiveBend / 100.0 - 69.0) / 12.0);

        if (trace) {
            if ((t - begin) % 480 == 0 && t < at(p.back().start + p.back().len)) {
                trace->push_back(float(double(t) / sr));
                trace->push_back(float(pitch + humanIntonation + tension + effectiveBend / 100.0));
            }
            continue;
        }

        const double bite = (slurred ? 0.35 * std::exp(-since / 0.016) : (0.64 + s.accent) * std::exp(-age / 0.034))
                          + 0.24 * crossCatchEnv;
        const double grit = std::clamp((k.bowPressure - 0.52) * 2.08, 0.0, 1.0);
        force *= 1.0 + 0.48 * grit * grit;
        if (lifted) {
            const double liftWindow = (n.art == STACCATO || n.art == MARCATO) ? 0.55 : 0.35;
            const double c = std::min(1.0, env / liftWindow);
            force *= c * c;
        }
        strings[which].grip.v0Base = (0.018 * stringProfile.rosin) - 0.009 * grit;

        const double fingerDarken = 1.18 * openBlend
            + std::max(0.81, 0.98 - 0.007 * stoppedCont) * (1.0 - openBlend);
        double nutCutHz = stringProfile.nutCutoffHz * fingerDarken * (0.90 + 0.30 * k.brightness + 0.14 * level);
        if (n.art == PONTICELLO) nutCutHz *= 1.42;
        else if (n.art == TASTO) nutCutHz *= 0.68;
        nutCutHz *= 1.0 + 0.0022 * std::clamp(effectiveBend, -40.0, 40.0);
        nutCutHz *= (1.0 - 0.42 * slideEnv) * (1.0 - 0.14 * trillHammerEnv - 0.04 * std::clamp(trillNow / 2.0, 0.0, 1.0));
        nutCutHz *= 1.0 + (0.06 * highNorm + 0.10 * slideEnv) * jitterLp;
        nutCutHz = std::clamp(nutCutHz, 2200.0, 0.44 * ssr);
        const double poleNut = std::clamp(std::exp(-2.0 * PI * nutCutHz / ssr), 0.03, 0.80);

        const double brCutHz = std::clamp(n.art == PONTICELLO ? 29000.0 : 22000.0, 9000.0, 0.46 * ssr);
        const double poleBr = std::clamp(std::exp(-2.0 * PI * brCutHz / ssr), 0.01, 0.35);
        const double gainBr = 0.9958 + 0.0010 * openBlend;

        const double dispA = std::clamp(stringProfile.dispersion * (1.0 + 0.040 * stoppedCont), -0.35, -0.02);
        // Wolf coupling focuses on stopped low-string notes near the B1+ resonance (~174.6 Hz).
        const double wolfProximity = std::exp(-std::pow((f - 174.61) / 40.0, 2.0));
        const double wolfKappa = stringProfile.wolfKappa * (0.20 + 0.80 * wolfProximity)
                               * (0.75 + 0.50 * std::clamp(double(k.bowPressure), 0.0, 1.0));

        const double w = 2.0 * PI * f / ssr;
        const double tauNut = std::atan2(poleNut * std::sin(w), 1.0 - poleNut * std::cos(w)) / w;
        const double tauBr  = std::atan2(poleBr  * std::sin(w), 1.0 - poleBr  * std::cos(w)) / w;
        const double tauAp  = (std::atan2(std::sin(w), dispA + std::cos(w))
                             - std::atan2(dispA * std::sin(w), 1.0 + dispA * std::cos(w))) / w;
        loop = std::max(10.0, ssr / f - (tauNut + tauBr + tauAp));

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
        const double spiccatoTap = (n.art == SPICCATO && since < 0.007)
            ? white * 0.011 * (0.4 + 0.6 * n.vel / 127.0) * std::sin(PI * since / 0.007)
            : 0.0;
        const double hairIntoString = (!pluck && force > 1e-6)
            ? rosinBand * (0.0085 + 0.016 * highNorm + 0.007 * cWeight + 0.028 * grit + 0.006 * crossCatchEnv) * bowAct * s.noise
            : 0.0;
        const double stringWoundScale = 1.55 - 0.18 * currentString;
        const double fingerScrape = (!pluck && slideEnv > 0.01)
            ? slideScrapeBand * (0.016 * slideEnv * slideSpeedGain * stringWoundScale * std::min(1.0, bowAct + 0.25))
            : 0.0;

        const double highStopLoss = (1.0 - openBlend) * 0.0045 * std::clamp((stoppedCont - 8.0) / 16.0, 0.0, 1.0);
        const double openRing = std::min(0.9986, stringProfile.loopGain + 0.0042);
        const double stopRing = std::min(0.9974, (stringProfile.loopGain - highStopLoss) * (0.9965 + 0.0035 * s.ring));
        const double ring = pluck ? pluckRing(n.art, f, noteTechnique)
                                  : (stopRing + (openRing - stopRing) * openBlend);

        const double sinceChange = changed ? double(t - changed) / sr : 1.0;
        const double sinceCross  = lastCrossAt ? double(t - lastCrossAt) / sr : 1.0;

        double fingerHit = 0.0;
        if (!pluck && fingerImpulseOnNote && sinceChange < 0.005) {
            const double tapShape = std::sin(PI * sinceChange / 0.005);
            const double runBoost = (n.art == RUNS) ? 1.45 : 0.46;
            const double amp = (fingerAction > 0 ? 0.022 : 0.014) * runBoost * (0.35 + 0.65 * level);
            fingerHit = slideScrapeBand * amp * tapShape;
        }

        lastBeta = beta;
        lastBrLen = brLen;
        lastPoleBr = poleBr;
        lastPoleNut = poleNut;
        lastDisp = dispA;
        lastWolf = wolfKappa;

        double nutGain = ring;
        if (!pluck && !lifted) {
            if (sinceChange < 0.009 && lastCrossAt != changed)
                nutGain *= (fingerAction > 0 ? 0.960 : 0.974);
            nutGain = std::max(0.935, nutGain - 0.010 * slideEnv - 0.009 * trillHammerEnv);
        }
        const double musJitter = (0.015 + 0.034 * highPos + 0.034 * bite + 0.028 * slideEnv)
                               * jitterLp * std::min(s.noise, 1.6);

        double subY0 = 0.0, subY1 = 0.0;
        for (int sub = 0; sub < os; ++sub) {
            const double whiteSub = (sub == 0) ? white : noise();
            const double grain = (0.7 * hiss + 0.3 * whiteSub)
                               * (0.021 + 0.050 * highPos + 0.014 * cWeight + 0.25 * grit)
                               * std::min(s.noise, 1.8) * (1.0 + 1.05 * bite);
            double sy = strings[which].run(loop, beta, poleNut, nutGain, poleBr, gainBr, dispA, wolfKappa,
                                           speed, force, grain, musJitter,
                                           (hit + spiccatoTap + trillHammerTap + fingerHit + hairIntoString) / os,
                                           fingerScrape / os, ssr);
            if (ringing) {
                if (lastCrossAt > 0 && sinceCross < 0.11)
                    sy *= 1.0 - 0.45 * std::exp(-sinceCross / 0.016);
                const double oldRingGain = ringWasOpen ? 0.996 : 0.978;
                sy += tail * strings[1 - which].run(ringLoop, lastBeta, lastPoleNut, oldRingGain,
                                                    lastPoleBr, 0.996, lastDisp, lastWolf,
                                                    0.0, 0.0, 0.0, 0.0, 0.0, 0.0, ssr);
                tail *= tailFade;
                if (tail < 1e-5) ringing = false;
            }
            if (sub == 0) subY0 = sy;
            else subY1 = sy;
        }
        double yString = (os == 2) ? (0.25 * prevSubY + 0.50 * subY0 + 0.25 * subY1) : subY0;
        if (os == 2) prevSubY = subY1;

        // Gentle high-register tone taper in upper thumb position while preserving deep C2-G4 command.
        const double rawToneScale = std::pow(1.0 - 0.42 * highNorm, 2.0);
        const double tonePitchScale = pluck ? (0.55 + 0.45 * rawToneScale)
                                            : (n.art == PONTICELLO ? (0.28 + 0.72 * rawToneScale) : rawToneScale);

        const double stringRegister = std::clamp((pitch - 36.0) / 38.0, 0.0, 1.0);
        const double cut = std::clamp((11600.0 + 3200.0 * stringRegister
                                     + 2800.0 * k.brightness * (0.25 + 0.75 * level))
                                     * stringProfile.spectralCut * s.bright, 2400.0, 0.46 * sr);
        const double c = std::exp(-2.0 * PI * cut / sr);
        tone = (1.0 - c) * yString + c * tone;
        double y = tone * tonePitchScale;

        if (!pluck && force > 1e-6) {
            const double slipW = strings[which].grip.slipping ? 1.0 : 0.55;
            const double rosinGain = 0.0230 * (1.0 + 0.48 * highNorm + 0.25 * cWeight + 1.5 * grit * grit + 0.35 * crossCatchEnv) * slipW;
            const double woodGain  = 0.0350 * (1.0 + 0.38 * highNorm + 0.30 * cWeight + 0.8 * bite);
            const double bowNoise = (rosinBand * rosinGain + woodBand * woodGain)
                                  * (1.0 + 0.75 * bite) * s.noise * bowAct * textureVariation;
            const double airArtScale = (n.art == TASTO) ? 1.35 : (n.art == SORDINO ? 0.50 : std::clamp(s.noise, 0.85, 1.55));
            const double airGain = 0.0145 * (1.0 + 0.20 * highNorm + 0.30 * cWeight + 0.30 * bite) * airArtScale * airAct * textureVariation;
            y += bowNoise + bowAirBand * airGain
               + slideScrapeBand * (0.0125 * slideEnv * slideSpeedGain * stringWoundScale * bowAct);
        }

        if (n.art == SORDINO) {
            const double muteCoeff = std::exp(-2.0 * PI * 1250.0 / sr);
            mute = (1.0 - muteCoeff) * y + muteCoeff * mute;
            y = 0.84 * mute;
        }
        if (n.art == COLLEGNO && since < 0.005)
            y += hiss * 0.16 * n.vel / 127.0;

        y *= (0.35 + 0.65 * express) * (0.2 + 0.8 * k.expression) * (pluck ? 1.52 : 1.0)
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
        if (pluck && since > 2.8) break;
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
        return cello::autoBend(midi, start, len, art, bpm, depth, rate);
    }
};

} // namespace wspo::cello

#define WSPO_INSTRUMENT_ID "cello"
#define WSPO_INSTRUMENT_NAME "Cello"
#define WSPO_INSTRUMENT_CATEGORY "Bowed strings"
#define WSPO_INSTRUMENT_LOW 36
#define WSPO_INSTRUMENT_HIGH 84
#define WSPO_INSTRUMENT_ENGINE ::wspo::cello::Engine