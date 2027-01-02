// DOUBLE BASS: its acoustic identity. C1/E1 upward, very large flat/arched body, tuned in fourths (E1-A1-D2-G2 + C1 ext.),
// A0 (~64 Hz), alternating Region A (39/64/88/114/142 Hz) for punchy C1-G2 bass, dry contrabass wood throat (176-452 Hz),
// Contrabass Bridge Hills (~600 Hz & ~1520 Hz), clean bright string definition, heavy slow bow, primary long-ringing pizzicato,
// tactile left-hand fingerboard taps & wound-string slide noises (arco & pizzicato), 8192-sample 2x oversampled waveguide,
// and E1/A1/D2/G2 sympathetic resonance. Playing techniques live in articulations/bowed_strings.h.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>
#include "../engine/instrument_api.h"
#include "../articulations/bowed_strings.h"

namespace wspo::double_bass {

const Style STYLE[15] = {
    {.095,.20,1,0,.72,0,1.10,1.02,1.10,.990},     // 0: SUSTAIN (heavy slow speak, deep contrabass weight, crisp edge)
    {.068,.17,1,0,.88,0,1.07,1.03,.92,.990},      // 1: LEGATO
    {.115,.22,1,0,1.25,0,1.10,1.02,1.10,.990},    // 2: VIBRATO (reserved)
    {.022,.140,.52,.48,0,0,1.16,1.12,1.55,.9925}, // 3: STACCATO (heavy detached bite, punchy wood ring)
    {.009,.088,.22,.78,0,0,1.10,1.16,2.05,.9955}, // 4: SPICCATO (slow weighty bounce & deep resonant tail)
    {.042,.092,.90,.35,.48,0,1.08,1.05,1.22,.990},// 5: DETACHE
    {.022,.125,.84,.85,.85,0,1.24,1.14,1.75,.991},// 6: MARCATO
    {.001,.02,0,0,0,0,1,.94,0,.9972},             // 7: PIZZICATO (primary contrabass voice: deep, long bloom, crisp finger snap)
    {.135,.23,1,0,.60,0,.94,.38,.55,.987},        // 8: SORDINO
    {.048,.110,1,.2,0,0,1.12,1.08,1.95,.990},     // 9: TREMOLO (reserved / stroke)
    {.060,.115,1,0,0,0,1.05,1.04,1.10,.990},      // 10: TRILL
    {.020,.060,.96,.15,0,0,1.08,1.07,1.12,.990},  // 11: RUNS
    {.001,.02,0,0,0,0,1,1.22,0,.978},             // 12: COLLEGNO
    {.082,.14,1,0,.45,.078,0.98,2.04,2.20,.990},  // 13: PONTICELLO
    {.135,.21,1,0,.62,.28,.82,.42,.82,.990}       // 14: TASTO
};

constexpr double BODY_GAIN = 0.78, FORCE_LO = 0.115, HIGH_EASE = 0.22;
static_assert(sizeof(STYLE) / sizeof(STYLE[0]) == ART_COUNT - 1, "one style per playable articulation");
constexpr Technique BASS_TECHNIQUE = {0.132, 0.175, 4.6, 5.2, 0.19, 0.085, 0.44, 3.20, 41.20, 2.65};

// Distinct physical open-string identities in fourths (E1, A1, D2, G2; C1 extension uses string 0).
struct StringProfile {
    int openMidi;
    double nutCutoffHz, loopGain, dispersion, bowPressure, bowPosition, torsionShare, rosin, spectralCut;
};
constexpr StringProfile BASS_STRINGS[4] = {
    { 28,  3000.0, 0.9922, -0.028, 1.150, 1.045, 0.185, 1.16, 0.92 }, // E1 (+C1 ext.): massive rope core, clean growl
    { 33,  4400.0, 0.9930, -0.042, 1.100, 1.025, 0.155, 1.10, 0.96 }, // A1: deep fundamental anchor, woody definition
    { 38,  6400.0, 0.9938, -0.068, 1.050, 1.000, 0.125, 1.05, 1.00 }, // D2: dry upright throat, singing punch
    { 43,  9000.0, 0.9945, -0.110, 1.000, 0.975, 0.095, 1.00, 1.06 }  // G2: solo contrabass clarity & fingerboard snap
};

inline int bassStringIndex(int midi) {
    int selected = midi > BASS_STRINGS[3].openMidi ? 3 : 0;
    int smallestStop = 1000;
    for (int i = 0; i < 4; ++i) {
        const int stopped = midi - BASS_STRINGS[i].openMidi;
        if (stopped >= 0 && stopped <= 27 && stopped < smallestStop) {
            selected = i;
            smallestStop = stopped;
        }
    }
    return selected;
}

inline std::vector<float> autoBend(int midi, int start, int len, int art, int bpm, float depth, float rate) {
    // Contrabass vibrato is wider and slower (~3.6-4.4 Hz) due to heavy string/hand inertia.
    const float bassRate = std::max(0.0f, rate * 0.36f);
    return autoBend(STYLE, midi, start, len, art, bpm, depth, bassRate);
}

inline double fingerboardGlide(double from, double to, double u) {
    u = std::clamp(u, 0.0, 1.0);
    const double uWarp = std::pow(u, to > from ? 1.18 : 0.86);
    const double s = smootherStep(uWarp);
    const double lFrom = std::pow(2.0, -from / 12.0);
    const double lTo   = std::pow(2.0, -to / 12.0);
    const double lNow  = lFrom + (lTo - lFrom) * s;
    return -12.0 * std::log2(lNow);
}

// 8192-sample delay buffer so C1 (32.7 Hz) and E1 (41.2 Hz) stay accurately tuned at all sample rates up to 192 kHz.
struct BassDelay {
    float b[8192] = {};
    int w = 0;
    void write(float v) { b[w++ & 8191] = v; }
};

inline double readDelay(const BassDelay& d, double delay) {
    delay = std::clamp(delay, 1.0, 8185.0);
    if (delay < 2.0) {
        const double f = delay - 1.0;
        const double x1 = d.b[(d.w - 1) & 8191];
        const double x2 = d.b[(d.w - 2) & 8191];
        return x1 + f * (x2 - x1);
    }
    const int i0 = int(std::floor(delay));
    const double f = delay - i0;
    const double xm1 = d.b[(d.w - (i0 - 1)) & 8191];
    const double x0  = d.b[(d.w - i0) & 8191];
    const double x1  = d.b[(d.w - (i0 + 1)) & 8191];
    const double x2  = d.b[(d.w - (i0 + 2)) & 8191];
    const double c0 = x0;
    const double c1 = -(1.0 / 3.0) * xm1 - 0.5 * x0 + x1 - (1.0 / 6.0) * x2;
    const double c2 = 0.5 * xm1 - x0 + 0.5 * x1;
    const double c3 = -(1.0 / 6.0) * xm1 + 0.5 * x0 - 0.5 * x1 + (1.0 / 6.0) * x2;
    return ((c3 * f + c2) * f + c1) * f + c0;
}

// Contrabass corpus & bridge radiativity model.
// Alternating Region A polarities (39-, 64+, 88-, 114+, 142-) eliminate the 2*E1 (82 Hz) cancellation dip
// so C1-G2 project strongly; lean 176-452 Hz modes keep upper registers dry/contrabass rather than cello-like;
// and Contrabass Bridge Hills (~600 Hz & ~1520 Hz) + Region D (1.85-9.2 kHz) give crisp brightness without low-end buzz.
inline std::vector<Mode> bodyModes(int ch, double r) {
    const double side = ch == 0 ? -1.0 : 1.0;
    std::vector<Mode> modes;
    Noise dirRand{0x7B3E19A5u};

    auto add = [&](double f, double q, double gain) {
        if (f >= 0.45 * r) return;
        const double rVar = dirRand();
        const double dirWeight = f < 190.0
            ? (1.0 - side * 0.015)
            : (1.0 + side * 0.16 * rVar);
        modes.emplace_back(f, q, gain * dirWeight, r);
    };

    // Region A (35-155 Hz): Alternating contrabass corpus modes for solid C1-G2 & 2*E1 (82 Hz) projection.
    add(39.0,   3.5, -1.06); // Sub-plate / lower air coupling (supports C1=32.7 & E1=41.2 Hz)
    add(64.0,   4.4,  0.88); // A0: Helmholtz f-hole mode (~B1/C2)
    add(88.0,   5.6, -0.76); // CBR: fills E1/A1 -> D2/G2 and keeps 2*E1 (82.4 Hz) strong
    add(114.0,  6.8,  0.98); // B1-: dominant contrabass top-plate breathing mode (~A#2)
    add(142.0,  8.2, -0.92); // B1+: upper corpus mode (~C#3, well below Cello B1+)

    // Region B (170-465 Hz): Dry, hollow contrabass wood throat (opposed to 142- to avoid Eb3 dip, lean vs Cello).
    add(176.0, 11.5,  0.46);
    add(214.0, 13.0, -0.40);
    add(260.0, 14.5, -0.36);
    add(315.0, 15.5,  0.36);
    add(380.0, 16.5,  0.34);
    add(452.0, 17.5, -0.36);

    // Region C (530-1520 Hz): Contrabass vocal throat, Bridge Hill (~600 Hz), and fingerboard clarity (~1520 Hz).
    add(530.0,  18.0,  0.40);
    add(625.0,  19.0,  0.44);
    add(730.0,  20.0, -0.46);
    add(850.0,  21.0, -0.44);
    add(980.0,  22.0,  0.40);
    add(1130.0, 23.0,  0.38);
    add(1300.0, 24.0, -0.36);
    add(1490.0, 25.0, -0.34);

    // Broad Contrabass Bridge Hill (~600 Hz) & upper string/fingerboard snap (~1520 Hz).
    add(600.0,  2.3,  0.34);
    add(1050.0, 2.8,  0.12);
    add(1520.0, 2.6,  0.24);

    // Region D (1850-9200 Hz): Silky bow attack definition, harmonic focus, pizzicato snap, and rosin air.
    Noise hiRand{0x6C4Bu};
    for (double f = 1850.0; f < 9200.0 && f < 0.45 * r; f *= 1.135) {
        const double envelope = std::pow(1850.0 / f, 0.84);
        const double amp = (0.26 * envelope) * (0.84 + 0.32 * (hiRand() + 1.0) * 0.5);
        const double q = 23.0 + 11.0 * std::log2(f / 1850.0);
        const double polarity = hiRand() < 0.0 ? -1.0 : 1.0;
        add(f, q, polarity * amp);
    }
    return modes;
}

struct Body {
    BassDelay open[2][4];
    double soft[2][4] = {}, openLength[4];
    double sympDc[2] = {}, sympDcCoeff, sympPole;
    std::vector<ViolinPeak> contour[2];
    std::vector<Mode> modes[2];
    ViolinHighPass subCut[2], bridgeDirectHp[2];
    double airLp[2] = {}, airCoeff;

    explicit Body(int sr)
        : sympDcCoeff(1.0 - std::exp(-2.0 * PI * 26.0 / sr)),
          sympPole(std::exp(-2.0 * PI * 5600.0 / sr)),
          subCut{ViolinHighPass(24.0, 0.707, sr), ViolinHighPass(24.0, 0.707, sr)},
          bridgeDirectHp{ViolinHighPass(1500.0, 0.65, sr), ViolinHighPass(1500.0, 0.65, sr)},
          airCoeff(std::exp(-2.0 * PI * 10400.0 / sr)) {
        for (int i = 0; i < 4; ++i) {
            const double fOpen = midiHz(BASS_STRINGS[i].openMidi);
            const double w = 2.0 * PI * fOpen / sr;
            const double phaseDelay = std::atan2(sympPole * std::sin(w), 1.0 - sympPole * std::cos(w)) / w;
            openLength[i] = sr / fOpen - phaseDelay;
        }
        for (int ch = 0; ch < 2; ++ch) {
            modes[ch] = bodyModes(ch, sr);
            // Deep C1/E1/A1 foundation, projecting ~580 Hz contrabass throat, clear ~2100 Hz string snap, smooth treble rolloff.
            contour[ch].emplace_back(58.0,    0.75, 0.68, sr);
            contour[ch].emplace_back(580.0,   0.55, 0.80, sr);
            contour[ch].emplace_back(2100.0,  0.45, 0.72, sr);
            contour[ch].emplace_back(6400.0, -1.20, 0.75, sr);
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
                soft[c][j] = (1.0 - sympPole) * 0.9950 * d + sympPole * soft[c][j];
                open[c][j].write(float(0.0016 * sx + soft[c][j]));
                ring += d;
            }
            x += 0.72 * ring;

            const double bodyIn = subCut[c].run(x);
            double y = 0.0;
            for (auto& mode : modes[c]) y += mode.run(bodyIn);

            y += 0.060 * bridgeDirectHp[c].run(bodyIn);

            for (auto& band : contour[c]) y = band.run(y);
            airLp[c] = (1.0 - airCoeff) * y + airCoeff * airLp[c];
            m[i] = float(BODY_GAIN * airLp[c]);
        }
    }
};

struct Friction {
    bool slipping = false;
    double v0Base = 0.020;
    double temp = 0.0;

    void reset() { slipping = false; temp = 0.0; }

    void cool(double dt, double bowSpeed) {
        slipping = false;
        const double tauCool = 0.00026 / (1.0 + 2.8 * std::fabs(bowSpeed));
        temp *= std::exp(-dt / tauCool);
    }

    double run(double dv, double force, double bowSpeed, double musJitter, double dt) {
        const double musCold = std::clamp(1.28 * (1.0 + musJitter), 0.94, 1.54);
        const double mud = 0.34;
        const double mus = mud + (musCold - mud) / (1.0 + temp);
        const double v0 = std::max(0.006, v0Base + 0.092 * std::fabs(bowSpeed));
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
                const double aHeat = 1.0 - std::exp(-dt / 0.000062);
                temp += aHeat * (targetTemp - temp);
                return std::copysign(addMag, dv);
            }
        }
        cool(dt, bowSpeed);
        return dv;
    }
};

struct String {
    BassDelay neck, bridge, ortho, twistNeck, twistBridge;
    double lpNut = 0.0, lpBrH = 0.0, lpBrV = 0.0, orthoLp = 0.0;
    double apState = 0.0, apPrevIn = 0.0;
    double dcX = 0.0, dcY = 0.0;
    double torsionShare = 0.15;
    Friction grip;

    void clear() {
        neck = BassDelay{}; bridge = BassDelay{}; ortho = BassDelay{};
        twistNeck = BassDelay{}; twistBridge = BassDelay{};
        lpNut = lpBrH = lpBrV = orthoLp = 0.0;
        apState = apPrevIn = dcX = dcY = 0.0;
        grip.reset();
    }

    static void stretch(BassDelay& d, double from, double to) {
        const BassDelay old = d;
        const int count = std::min(8000, int(to) + 8);
        for (int i = 1; i <= count; ++i)
            d.b[(d.w - i) & 8191] = float(readDelay(old, std::max(1.0, i * from / to)));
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

        constexpr double cosT = 0.903, sinT = 0.430;
        const double e1 =  cosT * inBrH + sinT * inBrV;
        const double e2 = -sinT * inBrH + cosT * inBrV;

        const double poleBr2 = std::min(0.48, poleBr + 0.095);
        const double gainBr2 = gainBr * 0.986;
        lpBrH = (1.0 - poleBr)  * gainBr  * e1 + poleBr  * lpBrH;
        lpBrV = (1.0 - poleBr2) * gainBr2 * e2 + poleBr2 * lpBrV;
        const double r1 = -lpBrH;
        const double r2 = -lpBrV;

        const double brReflH = cosT * r1 - sinT * r2;
        const double brReflV = sinT * r1 + cosT * r2;

        const double bowVLoss = force > 1e-6 ? 0.986 : 1.0;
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

        const double rawForce = 0.5 * ((e1 - r1) + 0.25 * (e2 - r2));
        const double dcPole = std::exp(-2.0 * PI * 10.0 / ssr);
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
    size_t begin = at(p[0].start), total = at(p.back().start + p.back().len) + sr * 9 / 10, i = 0;
    std::vector<String> strings(2);
    int which = 0;
    int currentString = bassStringIndex(p[0].midi);
    Noise noise{uint32_t(p[0].midi * 7919 + p[0].start * 31 + 1)};

    double pitch = p[0].midi, prevRawPitch = pitch, pitchFrom = pitch, pitchTo = pitch;
    double departTarget = pitch, arriveStart = pitch;
    size_t pitchTransitionStart = begin;
    double pitchTransitionFrames = 0.0;
    double activeCrossAt = 0.44;
    bool crossPending = false, crossTriggered = false;
    int pendingTargetString = currentString;

    double level = -1, tone = 0, hiss = 0, drift = 0, microPitch = 0, jitterLp = 0, hairRipple = 0,
           rosinLp = 0, rosinHp = 0, woodLp = 0, woodHp = 0, slideScrapeLp = 0, slideScrapeHp = 0,
           fingerTapLp = 0, fingerTapHp = 0,
           loop = 0, ringLoop = 0, brLen = 0, pan = p[0].pan;
    bool ringing = false;
    int fingerAction = 0;
    bool fingerImpulseOnNote = false;
    double tail = 0, tailFade = 1, prevSubY = 0,
           lastBeta = 0.145, lastBrLen = 0.0, lastPoleBr = 0.05, lastPoleNut = 0.24, lastDisp = -0.05, mute = 0;
    double prevTrillOffset = 0.0, trillHammerEnv = 0.0;
    size_t changed = 0, lastCrossAt = 0;
    bool crossed = false;

    const double microCoeff = 1.0 - std::exp(-2.0 * PI * 12.0 / sr);
    const double jitterCoeff = 1.0 - std::exp(-2.0 * PI * 95.0 / sr);
    const double rippleCoeff = 1.0 - std::exp(-2.0 * PI * 36.0 / sr);
    const double rosinLpCoeff = 1.0 - std::exp(-2.0 * PI * 4800.0 / sr);
    const double rosinHpCoeff = 1.0 - std::exp(-2.0 * PI * 420.0 / sr);
    const double woodLpCoeff  = 1.0 - std::exp(-2.0 * PI * 680.0 / sr);
    const double woodHpCoeff  = 1.0 - std::exp(-2.0 * PI * 85.0 / sr);
    const double scrapeLpCoeff = 1.0 - std::exp(-2.0 * PI * 3600.0 / sr);
    const double scrapeHpCoeff = 1.0 - std::exp(-2.0 * PI * 550.0 / sr);
    const double tapLpCoeff = 1.0 - std::exp(-2.0 * PI * 1350.0 / sr);
    const double tapHpCoeff = 1.0 - std::exp(-2.0 * PI * 220.0 / sr);
    const double brLenCoeff = 1.0 - std::exp(-2.0 * PI * 22.0 / sr);
    const double bendCenterCoeff = 1.0 - std::exp(-2.0 * PI * 1.4 / sr);
    const double slideAttCoeff = 1.0 - std::exp(-2.0 * PI * 145.0 / sr);
    const double slideRelCoeff = 1.0 - std::exp(-2.0 * PI * 34.0 / sr);
    const double trillHammerDecay = std::exp(-1.0 / (sr * 0.0085));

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
    for (auto& n : p) {
        const bool vibrato = n.effect == EFFECT_VIBRATO && !isPlucked(n.art);
        const int bendArt = vibrato ? VIBRATO : n.art;
        const float bendDepth = vibrato ? k.vibratoDepth : 0.0f;
        curves.push_back(n.points ? std::vector<float>(n.bend, n.bend + 2 * n.points)
                                  : autoBend(n.midi, n.start, live ? 64 : n.len, bendArt,
                                             bpm, bendDepth, k.vibratoSpeed));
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
            const int nextNaturalStr = bassStringIndex(p[i].midi);
            const bool diffStr = (nextNaturalStr != currentString);
            const int openOfCurr = BASS_STRINGS[currentString].openMidi;
            const int maxSameStrStop = (p[i].art == RUNS) ? 5 : 9;
            const bool stayOnCurr = diffStr
                && p[i].midi >= openOfCurr
                && (p[i].midi - openOfCurr) <= maxSameStrStop
                && jump <= 5;

            crossed = diffStr && !stayOnCurr;
            // On a 4ths-tuned bass, string crossings and shifts both involve audible left-hand finger placement.
            fingerAction = crossed
                ? (p[i].midi > BASS_STRINGS[nextNaturalStr].openMidi ? 1 : -1)
                : (p[i].midi > p[i - 1].midi ? 1 : (p[i].midi < p[i - 1].midi ? -1 : 0));
            pitchFrom = pitch;
            pitchTo = p[i].midi;
            pitchTransitionStart = t;
            prevTrillOffset = 0.0;
            trillHammerEnv = 0.0;

            const float glide = portamentoAmount(p[i - 1], p[i], bpm);
            if (cleanSlur(glide)) {
                crossPending = false;
                crossTriggered = false;
                fingerImpulseOnNote = (fingerAction != 0);
                if (!trace && loop > 0) {
                    if (crossed) {
                        strings[1 - which] = strings[which];
                        ringLoop = loop;
                        ringing = true;
                        tail = 0.88;
                        tailFade = std::exp(-1.0 / (ssr * 0.165));
                        strings[which].clear();
                        currentString = nextNaturalStr;
                        lastCrossAt = t;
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
                }
                pitch = pitchTo;
                pitchTransitionFrames = 0.0;
            } else {
                Noise vary{uint32_t(p[i].midi + 3) * 2654435761u ^ uint32_t(p[i].start + 7) * 2246822519u};
                // Long ~105 cm bass fingerboard demands deliberate left-hand shifts.
                double transSec = legatoTransitionTime(jump, glide, 1.38 + 0.12 * vary());
                const double noteDur = double(at(p[i].start + p[i].len) - at(p[i].start)) / sr;
                if (noteDur > 0.025) {
                    const double maxSec = (p[i].art == RUNS ? 0.56 : 0.80) * noteDur;
                    transSec = std::min(transSec, maxSec);
                }
                pitchTransitionFrames = transSec * sr;
                // Trigger tactile fingerboard placement on runs, pizzicato note changes, and cross-string arrivals.
                fingerImpulseOnNote = (fingerAction != 0)
                    && (p[i].art == RUNS || isPlucked(p[i].art) || !crossed);
                changed = t;
                if (crossed) {
                    crossPending = true;
                    crossTriggered = false;
                    pendingTargetString = nextNaturalStr;
                    activeCrossAt = (p[i].art == RUNS && jump <= 3) ? 0.25 : 0.44;
                    const double dir = (pitchTo >= pitchFrom) ? 1.0 : -1.0;
                    const double openCurr = BASS_STRINGS[currentString].openMidi;
                    const double openNext = BASS_STRINGS[nextNaturalStr].openMidi;
                    const double reach = (p[i].art == RUNS && jump <= 3) ? 0.20 : 0.34;
                    departTarget = std::clamp(pitchFrom + dir * std::min(4.0, reach * jump),
                                              openCurr, openCurr + 16.0);
                    arriveStart  = std::clamp(pitchTo - dir * std::min(4.0, reach * jump),
                                              openNext, openNext + 22.0);
                } else {
                    crossPending = false;
                    crossTriggered = false;
                }
            }
            varyGesture(p[i]);
        }

        const N& n = p[i];
        const double since = double(t - at(n.start)) / sr;
        const double age = double(t - begin) / sr;
        const double dur = double(at(n.start + n.len) - at(n.start)) / sr;
        const bool pluck = isPlucked(n.art), last = i + 1 == p.size(), slurred = i > 0;

        Technique noteTechnique = BASS_TECHNIQUE;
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
        if (pitchTransitionFrames > 0.0) {
            const double progress = std::clamp(double(t - pitchTransitionStart) / pitchTransitionFrames, 0.0, 1.0);
            if (crossPending) {
                if (progress < activeCrossAt) {
                    const double u1 = progress / activeCrossAt;
                    pitch = fingerboardGlide(pitchFrom, departTarget, u1);
                    portaActivity = std::sin(PI * std::clamp(u1, 0.0, 1.0)) * 0.85;
                } else {
                    if (!crossTriggered) {
                        crossTriggered = true;
                        if (!trace && loop > 0) {
                            strings[1 - which] = strings[which];
                            ringLoop = loop;
                            ringing = true;
                            tail = 0.84;
                            tailFade = std::exp(-1.0 / (ssr * 0.135));
                            strings[which].clear();
                        }
                        currentString = pendingTargetString;
                        lastCrossAt = t;
                        changed = t;
                    }
                    const double u2 = (progress - activeCrossAt) / (1.0 - activeCrossAt);
                    pitch = fingerboardGlide(arriveStart, pitchTo, u2);
                    portaActivity = std::sin(PI * std::clamp(u2, 0.0, 1.0));
                }
            } else {
                pitch = fingerboardGlide(pitchFrom, pitchTo, progress);
                portaActivity = std::sin(PI * progress);
            }
            if (progress >= 1.0) {
                pitch = pitchTo;
                pitchTransitionFrames = 0.0;
                crossPending = false;
            }
        } else {
            trillNow = trillOffset(n.art, since, noteTechnique);
            pitch = n.midi + trillNow;
        }

        const double pitchMoveSpeed = std::fabs(pitch - prevRawPitch) * sr;
        prevRawPitch = pitch;
        const double slideSpeedGain = std::clamp(0.55 + pitchMoveSpeed / 36.0, 0.55, 2.35);

        const StringProfile& stringProfile = BASS_STRINGS[currentString];
        const double stoppedCont = std::max(0.0, pitch - stringProfile.openMidi);
        const double openBlend = std::clamp(1.0 - stoppedCont / 0.35, 0.0, 1.0);
        strings[which].torsionShare = stringProfile.torsionShare;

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
                trillHammerTap = white * 0.0068;
            } else {
                trillHammerEnv *= trillHammerDecay;
            }
            prevTrillOffset = trillNow;
        } else {
            trillHammerEnv = 0.0;
            prevTrillOffset = 0.0;
        }

        // Heavy C1/E1/A1 string inertia (C1=24 -> C2=36) and thumb-position taper above D4 (62 -> 72).
        const double bassWeight = std::clamp((36.0 - pitch) / 12.0, 0.0, 1.0);
        const double highNorm = std::clamp((pitch - 60.0) / 14.0, 0.0, 1.0);
        const double highPos = std::clamp((pitch - 55.0) / 17.0, 0.0, 1.0);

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

        while (e + 1 < expr.size() && expr[e + 1].first <= t) ++e;
        double x = expr.empty() ? 96.0 : expr[e].second;
        if (e + 1 < expr.size() && t > expr[e].first)
            x += (expr[e + 1].second - x) * double(t - expr[e].first) / double(expr[e + 1].first - expr[e].first);
        if (live && live->expression() >= 0) x = live->expression() * 96.0;
        express += (x / 96.0 - express) * 0.002;

        const double want = n.vel / 127.0 * (0.3 + 0.7 * k.dynamics) * express;
        level = level < 0 ? want : level + (want - level) * (1.0 - std::exp(-1.0 / (sr * 0.092)));

        const double stopAt = bowStopTime(n.art, s, dur, live != nullptr, releaseAt >= 0,
                                          double(releaseAt - (long long)at(n.start)) / sr, noteTechnique);
        const bool lifted = last && since > stopAt;
        // Heavy E1/C1 rope strings require slower initial bow speak.
        const double startAtt = STYLE[p[0].art].att * (1.0 + 0.42 * bassWeight);
        const double env = bowEnvelope(n.art, s, startAtt, n.vel, age, since, stopAt, lifted, noteTechnique);
        const int strokeArt = n.effect == EFFECT_TREMOLO && !isPlucked(n.art) ? TREMOLO : n.art;
        const Stroke stroke = bowStroke(strokeArt, since, dur, noteTechnique);
        const double swell = phraseSwell(dur, since), dip = fingerChange(slurred, since);
        const double rock = 1.0 + std::clamp(0.0018 * bend, -0.03, 0.03);
        const double slideSpeedEase = 1.0 - 0.18 * slideEnv;
        double speed = rock * (0.028 + 0.155 * level) * env * stroke.speed * swell * dip * slideSpeedEase
                     * (1.0 + 2.5 * drift) * bowSpeedVariation;
        speed *= bowReversal(strokeArt, since, noteTechnique);

        const double highBetaScale = n.art == PONTICELLO ? 1.0 : (1.0 + 0.25 * std::clamp((stoppedCont - 7.0) / 17.0, 0.0, 1.0));
        const double nomBeta = std::clamp(
            (s.beta > 0.0 ? s.beta : 0.105 + 0.155 * k.bowPosition + bowPositionVariation)
            * stringProfile.bowPosition * highBetaScale * (1.0 + std::clamp(4.0 * drift, -0.12, 0.12)),
            0.04, 0.38);

        const double fNom = 440.0 * std::pow(2.0, (pitch + bend / 100.0 - 69.0) / 12.0);
        const double loopEst = std::max(10.0, ssr / fNom);
        const double targetBrLen = loopEst * nomBeta;
        if (brLen <= 0.0 || lastCrossAt == t) brLen = targetBrLen;
        else brLen += brLenCoeff * (targetBrLen - brLen);
        brLen = std::clamp(brLen, std::max(1.5, 0.78 * targetBrLen), std::min(0.42 * loopEst, 1.28 * targetBrLen));
        const double beta = std::clamp(brLen / loopEst, 0.04, 0.42);

        const double catchBoost = (0.45 + 0.38 * s.accent) * std::exp(-age / 0.055);
        const double forceEnv = (lifted || n.art == SPICCATO) ? env : std::max(env, catchBoost);
        const double slideForceEase = 1.0 - 0.10 * slideEnv;
        double force = pluck ? 0.0
                             : (FORCE_LO + 0.58 * k.bowPressure) * s.press * stringProfile.bowPressure
                               * (0.028 + 0.155 * level) / (0.85 * beta)
                               * forceEnv * stroke.force * slideForceEase * bowForceVariation
                               * (1.0 + 0.14 * bassWeight)
                               * std::pow(std::min(1.0, 390.0 / fNom), HIGH_EASE);

        if (!pluck && !lifted && env > 0.06 && n.art != STACCATO) {
            // Keep resting strokes above Schelleng F_min so C1/E1 stay locked cleanly on fundamental f0.
            force = std::max(force, 0.175 * std::fabs(speed) / (0.85 * beta) * env);
        }

        const double bowPull = pluck ? 0.0 : 0.030 * std::clamp(force, 0.0, 1.2) * (0.20 + 0.80 * highPos);
        const double organicPitch = pluck ? 0.0
            : (0.012 * (0.25 + 0.75 * highPos) + 0.016 * slideEnv) * microPitch;
        // Characteristic upright bass pluck pitch-bloom on hard pizzicato attacks.
        const double tension = n.art == PIZZICATO ? (0.03 + 0.09 * n.vel / 127.0) * std::exp(-since / 0.042) : 0.0;
        const double f = 440.0 * std::pow(2.0, (pitch + tension + bowPull + organicPitch + bend / 100.0 - 69.0) / 12.0);

        if (trace) {
            if ((t - begin) % 480 == 0 && t < at(p.back().start + p.back().len)) {
                trace->push_back(float(double(t) / sr));
                trace->push_back(float(pitch + tension + bend / 100.0));
            }
            continue;
        }

        const double bite = slurred ? 0.35 * std::exp(-since / 0.018) : (0.68 + s.accent) * std::exp(-age / 0.042);
        const double grit = std::clamp((k.bowPressure - 0.52) * 2.08, 0.0, 1.0);
        force *= 1.0 + 0.48 * grit * grit;
        if (lifted) {
            const double liftWindow = (n.art == STACCATO || n.art == MARCATO) ? 0.55 : 0.35;
            const double c = std::min(1.0, env / liftWindow);
            force *= c * c;
        }
        strings[which].grip.v0Base = (0.020 * stringProfile.rosin) - 0.009 * grit;

        const double fingerDarken = 1.18 * openBlend
            + std::max(0.81, 0.98 - 0.007 * stoppedCont) * (1.0 - openBlend);
        double nutCutHz = stringProfile.nutCutoffHz * fingerDarken * (0.90 + 0.30 * k.brightness + 0.14 * level);
        if (n.art == PONTICELLO) nutCutHz *= 1.42;
        else if (n.art == TASTO) nutCutHz *= 0.68;
        nutCutHz *= 1.0 + 0.0022 * std::clamp(bend, -40.0, 40.0);
        nutCutHz *= (1.0 - 0.42 * slideEnv) * (1.0 - 0.14 * trillHammerEnv - 0.04 * std::clamp(trillNow / 2.0, 0.0, 1.0));
        nutCutHz *= 1.0 + (0.06 * highNorm + 0.10 * slideEnv) * jitterLp;
        nutCutHz = std::clamp(nutCutHz, 1500.0, 0.44 * ssr);
        const double poleNut = std::clamp(std::exp(-2.0 * PI * nutCutHz / ssr), 0.03, 0.80);

        const double brCutHz = std::clamp(n.art == PONTICELLO ? 25000.0 : 15500.0, 7500.0, 0.46 * ssr);
        const double poleBr = std::clamp(std::exp(-2.0 * PI * brCutHz / ssr), 0.01, 0.42);
        const double gainBr = 0.9960 + 0.0010 * openBlend;

        const double dispA = std::clamp(stringProfile.dispersion * (1.0 + 0.038 * stoppedCont), -0.34, -0.02);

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

        fingerTapLp += tapLpCoeff * (white2 - fingerTapLp);
        fingerTapHp += tapHpCoeff * (fingerTapLp - fingerTapHp);
        const double fingerTapBand = fingerTapLp - fingerTapHp;

        const double bowAct = std::clamp(std::fabs(speed) / 0.13, 0.0, 1.5) * std::min(1.0, force / 0.04);
        const double slideDrive = pluck ? 0.55 : std::clamp(bowAct + 0.25, 0.25, 1.35);
        const double hit = pluck ? pluckExcitation(n.art, n.vel, since * sr, loop / os, soft, noteTechnique) : 0.0;
        const double spiccatoTap = (n.art == SPICCATO && since < 0.008)
            ? white * 0.012 * (0.4 + 0.6 * n.vel / 127.0) * std::sin(PI * since / 0.008)
            : 0.0;
        const double hairIntoString = (!pluck && force > 1e-6)
            ? rosinBand * (0.004 + 0.014 * highNorm + 0.004 * bassWeight + 0.025 * grit) * bowAct * s.noise
            : 0.0;
        const double stringWoundScale = 1.65 - 0.18 * currentString;
        const double fingerScrape = (slideEnv > 0.01)
            ? slideScrapeBand * (0.022 * slideEnv * slideSpeedGain * stringWoundScale * slideDrive)
            : 0.0;

        const double highStopLoss = (1.0 - openBlend) * 0.0042 * std::clamp((stoppedCont - 8.0) / 16.0, 0.0, 1.0);
        const double openRing = std::min(0.9988, stringProfile.loopGain + 0.0044);
        const double stopRing = std::min(0.9975, (stringProfile.loopGain - highStopLoss) * (0.9965 + 0.0035 * s.ring));
        const double ring = pluck ? pluckRing(n.art, f, noteTechnique)
                                  : (stopRing + (openRing - stopRing) * openBlend);

        const double sinceChange = changed ? double(t - changed) / sr : 1.0;
        const double sinceCross  = lastCrossAt ? double(t - lastCrossAt) / sr : 1.0;

        double fingerHit = 0.0;
        double fingerDirectTap = 0.0;
        if (fingerImpulseOnNote && sinceChange < 0.0075) {
            const double tapShape = std::sin(PI * sinceChange / 0.0075);
            const double runBoost = (n.art == RUNS) ? 1.45 : 1.0;
            const double velScale = 0.35 + 0.65 * level;
            const double amp = (fingerAction > 0 ? 0.032 : 0.022) * runBoost * velScale;
            fingerHit = slideScrapeBand * amp * tapShape;
            // Ebony fingerboard knock + wound-string placement transient so left-hand finger noise reads clearly.
            fingerDirectTap = (0.026 * fingerTapBand + 0.016 * slideScrapeBand)
                            * (fingerAction > 0 ? 1.15 : 0.85) * runBoost * velScale * tapShape;
        }

        lastBeta = beta;
        lastBrLen = brLen;
        lastPoleBr = poleBr;
        lastPoleNut = poleNut;
        lastDisp = dispA;

        double nutGain = ring;
        if (!pluck && !lifted) {
            if (sinceChange < 0.010 && lastCrossAt != changed)
                nutGain *= (fingerAction > 0 ? 0.985 : 0.990);
            nutGain = std::max(0.955, nutGain - 0.005 * slideEnv - 0.005 * trillHammerEnv);
        }
        const double musJitter = (0.010 + 0.028 * highPos + 0.022 * bite + 0.022 * slideEnv)
                               * jitterLp * std::min(s.noise, 1.5);

        double subY0 = 0.0, subY1 = 0.0;
        for (int sub = 0; sub < os; ++sub) {
            const double whiteSub = (sub == 0) ? white : noise();
            const double grain = (0.7 * hiss + 0.3 * whiteSub)
                               * (0.016 + 0.046 * highPos + 0.010 * bassWeight + 0.24 * grit)
                               * std::min(s.noise, 1.7) * (1.0 + 1.0 * bite);
            double sy = strings[which].run(loop, beta, poleNut, nutGain, poleBr, gainBr, dispA,
                                           speed, force, grain, musJitter,
                                           (hit + spiccatoTap + trillHammerTap + fingerHit + hairIntoString) / os,
                                           fingerScrape / os, ssr);
            if (ringing) {
                if (lastCrossAt > 0 && sinceCross < 0.13)
                    sy *= 1.0 - 0.45 * std::exp(-sinceCross / 0.018);
                sy += tail * strings[1 - which].run(ringLoop, lastBeta, lastPoleNut, 0.9965,
                                                    lastPoleBr, 0.996, lastDisp, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, ssr);
                tail *= tailFade;
                if (tail < 1e-5) ringing = false;
            }
            if (sub == 0) subY0 = sy;
            else subY1 = sy;
        }
        double yString = (os == 2) ? (0.25 * prevSubY + 0.50 * subY0 + 0.25 * subY1) : subY0;
        if (os == 2) prevSubY = subY1;

        const double rawToneScale = std::pow(1.0 - 0.38 * highNorm, 2.0);
        const double tonePitchScale = pluck ? (0.58 + 0.42 * rawToneScale)
                                            : (n.art == PONTICELLO ? (0.30 + 0.70 * rawToneScale) : rawToneScale);

        const double stringRegister = std::clamp((pitch - 24.0) / 38.0, 0.0, 1.0);
        const double cut = std::clamp((6800.0 + 3800.0 * stringRegister
                                     + 2600.0 * k.brightness * (0.25 + 0.75 * level))
                                     * stringProfile.spectralCut * s.bright, 1600.0, 0.46 * sr);
        const double c = std::exp(-2.0 * PI * cut / sr);
        tone = (1.0 - c) * yString + c * tone;
        double y = tone * tonePitchScale + fingerDirectTap;

        if (!pluck && force > 1e-6) {
            const double slipW = strings[which].grip.slipping ? 1.0 : 0.55;
            const double rosinGain = 0.0135 * (1.0 + 0.48 * highNorm + 0.14 * bassWeight + 1.4 * grit * grit) * slipW;
            const double woodGain  = 0.0320 * (1.0 + 0.36 * highNorm + 0.28 * bassWeight + 0.8 * bite);
            const double bowNoise = (rosinBand * rosinGain + woodBand * woodGain)
                                  * (1.0 + 0.75 * bite) * s.noise * bowAct * textureVariation;
            y += bowNoise;
        }
        if (slideEnv > 0.01) {
            y += slideScrapeBand * (0.022 * slideEnv * slideSpeedGain * stringWoundScale * slideDrive);
        }
        if (n.art == PIZZICATO && since < 0.008) {
            const double pluckPad = std::sin(PI * since / 0.008);
            y += (0.028 * fingerTapBand + 0.012 * slideScrapeBand) * (0.35 + 0.65 * n.vel / 127.0) * pluckPad;
        }

        if (n.art == SORDINO) {
            const double muteCoeff = std::exp(-2.0 * PI * 980.0 / sr);
            mute = (1.0 - muteCoeff) * y + muteCoeff * mute;
            y = 0.84 * mute;
        }
        if (n.art == COLLEGNO && since < 0.006)
            y += hiss * 0.17 * n.vel / 127.0;

        y *= (0.35 + 0.65 * express) * (0.2 + 0.8 * k.expression) * (pluck ? 1.62 : 1.0)
           * std::min(1.0, double(total - t) / (0.035 * sr));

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
        if (pluck && since > 3.6) break;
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
        return double_bass::autoBend(midi, start, len, art, bpm, depth, rate);
    }
};

} // namespace wspo::double_bass

#define WSPO_INSTRUMENT_ID "double_bass"
#define WSPO_INSTRUMENT_NAME "Double Bass"
#define WSPO_INSTRUMENT_CATEGORY "Bowed strings"
#define WSPO_INSTRUMENT_LOW 24
#define WSPO_INSTRUMENT_HIGH 72
#define WSPO_INSTRUMENT_ENGINE ::wspo::double_bass::Engine