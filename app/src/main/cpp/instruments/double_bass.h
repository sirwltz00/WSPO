// DOUBLE BASS: its acoustic identity. C1/E1 upward, large resonant body tuned in fourths (E1-A1-D2-G2 + C1 ext.),
// coherent Region A (44/62/85/106/138 Hz) for warm C1-G2 projection, dry contrabass wood throat (174-454 Hz),
// Contrabass Bridge Hill (~590 Hz), thick-string loop damping, balanced velvety bow friction, blooming fleshy pizzicato,
// subtle left-hand fingerboard taps & slide dynamics, 8192-sample 2x oversampled waveguide,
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
    {.095,.20,1,0,.72,0,1.06,.98,1.00,.990},     // 0: SUSTAIN (heavy slow speak, deep contrabass weight, smooth edge)
    {.068,.17,1,0,.88,0,1.03,.99,.82,.990},      // 1: LEGATO
    {.115,.22,1,0,1.25,0,1.06,.98,1.00,.990},    // 2: VIBRATO (reserved)
    {.022,.140,.52,.48,0,0,1.12,1.06,1.45,.9925},// 3: STACCATO (heavy detached bite, punchy wood ring)
    {.009,.088,.22,.78,0,0,1.06,1.10,1.95,.9955},// 4: SPICCATO (slow weighty bounce & deep resonant tail)
    {.042,.092,.90,.35,.48,0,1.04,1.01,1.15,.990},// 5: DETACHE
    {.022,.125,.84,.85,.85,0,1.18,1.08,1.65,.991},// 6: MARCATO
    {.001,.02,0,0,0,0,1,.92,0,.9972},            // 7: PIZZICATO (primary contrabass voice: deep, long bloom, fleshy snap)
    {.135,.23,1,0,.60,0,.92,.36,.50,.987},       // 8: SORDINO
    {.048,.110,1,.2,0,0,1.08,1.04,1.85,.990},    // 9: TREMOLO (reserved / stroke)
    {.060,.115,1,0,0,0,1.02,1.00,1.02,.990},     // 10: TRILL
    {.020,.060,.96,.15,0,0,1.04,1.02,1.05,.990}, // 11: RUNS
    {.001,.02,0,0,0,0,1,1.18,0,.978},            // 12: COLLEGNO
    {.082,.14,1,0,.45,.078,0.96,1.95,2.10,.990}, // 13: PONTICELLO
    {.135,.21,1,0,.62,.28,.78,.40,.78,.990}      // 14: TASTO
};

constexpr double BODY_GAIN = 0.78, FORCE_LO = 0.060, HIGH_EASE = 0.22;
static_assert(sizeof(STYLE) / sizeof(STYLE[0]) == ART_COUNT - 1, "one style per playable articulation");
constexpr Technique BASS_TECHNIQUE = {0.132, 0.175, 4.6, 5.2, 0.19, 0.085, 0.44, 3.20, 41.20, 2.65};

// Distinct physical open-string identities in fourths (E1, A1, D2, G2; C1 extension uses string 0).
// Thick heavy-gauge rope/steel strings exhibit strong internal HF damping.
struct StringProfile {
    int openMidi;
    double nutCutoffHz, loopGain, dispersion, bowPressure, bowPosition, torsionShare, rosin, spectralCut;
};
constexpr StringProfile BASS_STRINGS[4] = {
    { 28,  1550.0, 0.9922, -0.028, 1.060, 1.040, 0.155, 1.12, 0.90 }, // E1 (+C1 ext.): massive rope core, deep warm growl
    { 33,  2150.0, 0.9930, -0.042, 1.030, 1.020, 0.130, 1.08, 0.95 }, // A1: deep fundamental anchor, woody focus
    { 38,  3000.0, 0.9938, -0.068, 1.000, 1.000, 0.105, 1.04, 1.00 }, // D2: dry upright throat, singing punch
    { 43,  4200.0, 0.9945, -0.108, 0.965, 0.975, 0.080, 1.00, 1.06 }  // G2: solo contrabass clarity & fingerboard snap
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

inline std::vector<float> autoBend(int midi, int start, int len, int art, int bpm, float depth, float rate, int shape = 0) {
    // Contrabass vibrato is wider and slower (~3.35-4.2 Hz) due to heavy string/hand inertia.
    const float bassRate = std::max(0.0f, rate * 0.36f);
    return autoBend(STYLE, midi, start, len, art, bpm, depth, bassRate, 3.35, 4.4, shape);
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
    return fingerboardGlide(from, to, u, to > from ? 1.18 : 0.86);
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
// Coherent Region A modes (44+ sub/floor, 62+ A0, 85+ CBR, 106+ B1-, 138+ B1+) prevent 50 Hz phase cancellation
// and deliver warm, grounded C1-G2 power; lean 174-454 Hz throat keeps upper notes dry/contrabass;
// and a broad Bridge Hill (~590 Hz) + gentle upper wood air give natural acoustic definition without plastic buzz.
inline std::vector<Mode> bodyModes(int ch, double r) {
    const double side = ch == 0 ? -1.0 : 1.0;
    std::vector<Mode> modes;
    Noise dirRand{0x7B3E19A5u};

    auto add = [&](double f, double q, double gain) {
        if (f >= 0.45 * r) return;
        const double rVar = dirRand();
        const double dirWeight = f < 480.0
            ? (1.0 - side * 0.012)
            : (1.0 + side * 0.090 * rVar);
        modes.emplace_back(f, q, gain * dirWeight, r);
    };

    // Region A (40-155 Hz): Coherent contrabass corpus & floor coupling for solid C1-G2 projection.
    add(44.0,   3.2,  0.46); // Stage-floor / sub-plate compliance (supports C1=32.7 & E1=41.2 Hz cleanly)
    add(62.0,   6.0,  0.92); // A0: Helmholtz f-hole cavity mode (~B1/C2)
    add(85.0,   7.8,  0.34); // CBR: fills E1/A1 -> D2/G2 smoothly
    add(106.0,  8.5,  1.04); // B1-: dominant contrabass top-plate breathing peak (~100 Hz impedance peak)
    add(138.0,  9.5,  0.82); // B1+: upper corpus mode (~C#3, below Cello B1+)

    // Region B (170-465 Hz): Dry, hollow contrabass wood throat (leaner than Cello).
    add(174.0, 12.0,  0.36);
    add(214.0, 13.5,  0.34);
    add(260.0, 14.5, -0.30);
    add(316.0, 15.5, -0.30);
    add(382.0, 16.5,  0.28);
    add(454.0, 17.5,  0.26);

    // Region C (530-1520 Hz): Contrabass vocal throat, Bridge Hill (~590 Hz), and wooden fingerboard clarity.
    add(535.0,  18.5,  0.32);
    add(625.0,  19.5,  0.36);
    add(735.0,  20.5,  0.34);
    add(860.0,  21.5, -0.32);
    add(995.0,  22.5, -0.30);
    add(1145.0, 23.5,  0.28);
    add(1310.0, 24.5,  0.26);
    add(1490.0, 25.5,  0.24);

    // Broad Contrabass Bridge Hill (~590 Hz) & restrained upper clarity (~1320 Hz).
    add(590.0,  2.3,  0.26);
    add(1320.0, 2.6,  0.16);

    // Region D (1680-6400 Hz): Subtle bow attack & pizzicato wood transient without brittle upper glare.
    Noise hiRand{0x6C4Bu};
    for (double f = 1680.0; f < 6400.0 && f < 0.45 * r; f *= 1.14) {
        const double envelope = std::pow(1680.0 / f, 1.05);
        const double amp = (0.17 * envelope) * (0.84 + 0.32 * (hiRand() + 1.0) * 0.5);
        const double q = 24.0 + 11.0 * std::log2(f / 1680.0);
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
        : sympDcCoeff(1.0 - std::exp(-2.0 * PI * 28.0 / sr)),
          sympPole(std::exp(-2.0 * PI * 1800.0 / sr)),
          subCut{ViolinHighPass(26.0, 0.707, sr), ViolinHighPass(26.0, 0.707, sr)},
          bridgeDirectHp{ViolinHighPass(1650.0, 0.65, sr), ViolinHighPass(1650.0, 0.65, sr)},
          airCoeff(std::exp(-2.0 * PI * 8800.0 / sr)) {
        for (int i = 0; i < 4; ++i) {
            const double fOpen = midiHz(BASS_STRINGS[i].openMidi);
            const double w = 2.0 * PI * fOpen / sr;
            const double phaseDelay = std::atan2(sympPole * std::sin(w), 1.0 - sympPole * std::cos(w)) / w;
            openLength[i] = sr / fOpen - phaseDelay;
        }
        for (int ch = 0; ch < 2; ++ch) {
            modes[ch] = bodyModes(ch, sr);
            contour[ch].emplace_back(62.0,    1.10, 0.72, sr);
            contour[ch].emplace_back(250.0,  -0.75, 0.75, sr);
            contour[ch].emplace_back(600.0,   0.40, 0.80, sr);
            contour[ch].emplace_back(2400.0, -1.60, 0.75, sr);
            contour[ch].emplace_back(5200.0, -3.20, 0.75, sr);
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
                open[c][j].write(float(0.0007 * sx + soft[c][j]));
                ring += d;
            }
            x += 0.30 * ring;

            const double bodyIn = subCut[c].run(x);
            double y = 0.0;
            for (auto& mode : modes[c]) y += mode.run(bodyIn);

            y += 0.024 * bridgeDirectHp[c].run(bodyIn);

            for (auto& band : contour[c]) y = band.run(y);
            airLp[c] = (1.0 - airCoeff) * y + airCoeff * airLp[c];
            m[i] = float(BODY_GAIN * airLp[c]);
        }
    }
};

struct Friction {
    bool slipping = false;
    double v0Base = 0.019;
    double temp = 0.0;

    void reset() { slipping = false; temp = 0.0; }

    void cool(double dt, double bowSpeed) {
        slipping = false;
        const double tauCool = 0.00024 / (1.0 + 2.8 * std::fabs(bowSpeed));
        temp *= std::exp(-dt / tauCool);
    }

    double run(double dv, double force, double bowSpeed, double musJitter, double dt) {
        const double musCold = std::clamp(1.20 * (1.0 + musJitter), 0.92, 1.46);
        const double mud = 0.34;
        const double mus = mud + (musCold - mud) / (1.0 + temp);
        const double v0 = std::max(0.006, v0Base + 0.090 * std::fabs(bowSpeed));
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
                const double aHeat = 1.0 - std::exp(-dt / 0.000060);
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
    double apStateV = 0.0, apPrevInV = 0.0;
    double dcX = 0.0, dcY = 0.0;
    double torsionShare = 0.13;
    Friction grip;

    void clear() {
        neck = BassDelay{}; bridge = BassDelay{}; ortho = BassDelay{};
        twistNeck = BassDelay{}; twistBridge = BassDelay{};
        lpNut = lpBrH = lpBrV = orthoLp = 0.0;
        apState = apPrevIn = apStateV = apPrevInV = dcX = dcY = 0.0;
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
        stretch(twistNeck, std::max(2.0, fromNk / 4.2), std::max(2.0, toNk / 4.2));
        stretch(twistBridge, std::max(2.0, oldBrLen / 4.2), std::max(2.0, newBrLen / 4.2));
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

        const double poleBr2 = std::min(0.46, poleBr + 0.075);
        const double gainBr2 = gainBr * 0.986;
        lpBrH = (1.0 - poleBr)  * gainBr  * e1 + poleBr  * lpBrH;
        lpBrV = (1.0 - poleBr2) * gainBr2 * e2 + poleBr2 * lpBrV;
        const double r1 = -lpBrH;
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

        const double tbDelay = loop * beta / 4.2;
        const double tnDelay = loop * (1.0 - beta) / 4.2;
        const double tbMix = std::clamp((tbDelay - 1.2) / 0.8, 0.0, 1.0);
        const double tnMix = std::clamp((tnDelay - 1.2) / 0.8, 0.0, 1.0);
        const double tb = tbMix > 0.0 ? -0.72 * tbMix * readDelay(twistBridge, std::max(1.0, tbDelay)) : 0.0;
        const double tn = tnMix > 0.0 ? -0.72 * tnMix * readDelay(twistNeck, std::max(1.0, tnDelay)) : 0.0;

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
    size_t pitchTransitionStart = begin, landingStart = begin;
    double pitchTransitionFrames = 0.0;
    double activeCrossAt = 0.44, transWarpPow = 1.0;
    bool crossPending = false, crossTriggered = false;
    int pendingTargetString = currentString;

    double level = -1, tone = 0, hiss = 0, drift = 0, microPitch = 0, jitterLp = 0, hairRipple = 0,
           rosinLp = 0, rosinHp = 0, woodLp = 0, woodHp = 0, slideScrapeLp = 0, slideScrapeHp = 0,
           fingerTapLp = 0, fingerTapHp = 0, fleshLp = 0,
           loop = 0, ringLoop = 0, brLen = 0, pan = p[0].pan;
    bool ringing = false;
    int fingerAction = 0;
    bool fingerImpulseOnNote = false;
    double tail = 0, tailFade = 1, prevSubY = 0,
           lastBeta = 0.145, lastBrLen = 0.0, lastPoleBr = 0.05, lastPoleNut = 0.24, lastDisp = -0.05, mute = 0;
    double prevTrillOffset = 0.0, trillHammerEnv = 0.0;
    size_t changed = 0, lastCrossAt = 0;
    bool crossed = false, ringWasOpen = true;

    double landingErrCents = 0.0, landingErrTau = 0.110;
    double dipCenterSec = 0.010, dipWidthSec = 0.019, dipDepthAmt = 0.095;
    double anticipEase = 0.0, crossCatchEnv = 0.0;

    const double microCoeff = 1.0 - std::exp(-2.0 * PI * 12.0 / sr);
    const double jitterCoeff = 1.0 - std::exp(-2.0 * PI * 95.0 / sr);
    const double rippleCoeff = 1.0 - std::exp(-2.0 * PI * 36.0 / sr);
    const double rosinLpCoeff = 1.0 - std::exp(-2.0 * PI * 4200.0 / sr);
    const double rosinHpCoeff = 1.0 - std::exp(-2.0 * PI * 400.0 / sr);
    const double woodLpCoeff  = 1.0 - std::exp(-2.0 * PI * 620.0 / sr);
    const double woodHpCoeff  = 1.0 - std::exp(-2.0 * PI * 80.0 / sr);
    const double scrapeLpCoeff = 1.0 - std::exp(-2.0 * PI * 2800.0 / sr);
    const double scrapeHpCoeff = 1.0 - std::exp(-2.0 * PI * 480.0 / sr);
    const double tapLpCoeff = 1.0 - std::exp(-2.0 * PI * 520.0 / sr);
    const double tapHpCoeff = 1.0 - std::exp(-2.0 * PI * 140.0 / sr);
    const double brLenCoeff = 1.0 - std::exp(-2.0 * PI * 16.0 / sr);
    const double bendCenterCoeff = 1.0 - std::exp(-2.0 * PI * 1.4 / sr);
    const double slideAttCoeff = 1.0 - std::exp(-2.0 * PI * 140.0 / sr);
    const double slideRelCoeff = 1.0 - std::exp(-2.0 * PI * 34.0 / sr);
    const double gestureCoeff = 1.0 - std::exp(-2.0 * PI * 18.0 / sr);
    const double anticipAttCoeff = 1.0 - std::exp(-2.0 * PI * 150.0 / sr);
    const double anticipRelCoeff = 1.0 - std::exp(-2.0 * PI * 60.0 / sr);
    const double crossCatchDecay = std::exp(-1.0 / (sr * 0.022));
    const double trillHammerDecay = std::exp(-1.0 / (sr * 0.0085));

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
            const int nextNaturalStr = bassStringIndex(p[i].midi);
            const bool diffStr = (nextNaturalStr != currentString);
            const int openOfCurr = BASS_STRINGS[currentString].openMidi;
            const int maxSameStrStop = (p[i].art == RUNS) ? 5 : 9;
            const bool stayOnCurr = diffStr
                && p[i].midi >= openOfCurr
                && (p[i].midi - openOfCurr) <= maxSameStrStop
                && jump <= 5;

            crossed = diffStr && !stayOnCurr;
            const bool pitchChanged = (std::fabs(double(p[i].midi) - pitch) >= 0.25) || crossed;
            // On a 4ths-tuned bass, string crossings and shifts both involve left-hand finger placement.
            fingerAction = crossed
                ? (p[i].midi > BASS_STRINGS[nextNaturalStr].openMidi ? 1 : -1)
                : (p[i].midi > p[i - 1].midi ? 1 : (p[i].midi < p[i - 1].midi ? -1 : 0));
            pitchFrom = pitch;
            pitchTo = p[i].midi;
            pitchTransitionStart = t;
            prevTrillOffset = 0.0;
            trillHammerEnv = 0.0;

            Noise transVary{uint32_t(p[i].midi + 3) * 2654435761u
                          ^ uint32_t(p[i].start + 7) * 2246822519u
                          ^ uint32_t(p[i].track + 11) * 3266489917u};
            auto transUnit = [&]() { return 0.5 * (transVary() + 1.0); };
            transWarpPow = (pitchTo > pitchFrom ? 1.18 : 0.86) * (0.84 + 0.32 * transUnit());

            const float glide = portamentoAmount(p[i - 1], p[i], bpm);
            if (!pitchChanged) {
                crossPending = false;
                crossTriggered = false;
                fingerImpulseOnNote = false;
                pitch = pitchTo;
                pitchTransitionFrames = 0.0;
                landingErrCents = 0.0;
                landingStart = t;
                dipCenterSec = 0.007 + 0.006 * transUnit();
                dipWidthSec = 0.014 + 0.010 * transUnit();
                dipDepthAmt = 0.090 + 0.035 * transUnit();
            } else if (cleanSlur(glide)) {
                crossPending = false;
                crossTriggered = false;
                fingerImpulseOnNote = (fingerAction != 0);
                ringWasOpen = std::fabs(pitchFrom - BASS_STRINGS[currentString].openMidi) < 0.35;
                if (!trace && loop > 0) {
                    if (crossed) {
                        strings[1 - which] = strings[which];
                        ringLoop = loop;
                        ringing = true;
                        tail = ringWasOpen ? 0.86 : 0.66;
                        tailFade = std::exp(-1.0 / (ssr * (ringWasOpen ? 0.16 : 0.062)));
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
                    const double baseSpread = (p[i].art == RUNS ? 3.5 : 5.5) + std::min(8.0, 0.85 * jump) + (crossed ? 2.5 : 0.0);
                    const double dirBias = (p[i].midi > p[i - 1].midi) ? -0.25 : 0.05;
                    landingErrCents = std::clamp(baseSpread * (transVary() + dirBias) * (p[i].points > 0 ? 0.25 : 1.0), -15.0, 15.0);
                    landingErrTau = (p[i].art == RUNS ? 0.052 : 0.105) * (0.78 + 0.46 * transUnit());
                } else {
                    landingErrCents = 0.0;
                }
                dipCenterSec = 0.006 + 0.007 * transUnit();
                dipWidthSec = 0.013 + 0.012 * transUnit();
                dipDepthAmt = (p[i].art == RUNS ? 0.065 : 0.085) + (crossed ? 0.038 : 0.0) + 0.040 * transUnit();
            } else {
                // Long ~105 cm bass fingerboard demands deliberate left-hand shifts.
                double transSec = legatoTransitionTime(jump, glide, 1.18 + 0.30 * transUnit());
                const double noteDur = double(at(p[i].start + p[i].len) - at(p[i].start)) / sr;
                if (noteDur > 0.025) {
                    const double maxSec = (p[i].art == RUNS ? 0.56 : 0.80) * noteDur;
                    transSec = std::min(transSec, maxSec);
                }
                pitchTransitionFrames = transSec * sr;
                landingStart = pitchTransitionStart + size_t(0.82 * pitchTransitionFrames);
                fingerImpulseOnNote = (fingerAction != 0)
                    && (p[i].art == RUNS || isPlucked(p[i].art) || p[i].art == LEGATO || !crossed);
                changed = t;
                if (!isPlucked(p[i].art) && jump > 0) {
                    const double baseSpread = (p[i].art == RUNS ? 3.8 : 6.0) + std::min(8.5, 0.90 * jump) + (crossed ? 2.8 : 0.0);
                    const double dirBias = (p[i].midi > p[i - 1].midi) ? -0.26 : 0.06;
                    landingErrCents = std::clamp(baseSpread * (transVary() + dirBias) * (p[i].points > 0 ? 0.25 : 1.0), -15.5, 15.5);
                    landingErrTau = (p[i].art == RUNS ? 0.052 : 0.112) * (0.78 + 0.48 * transUnit());
                } else {
                    landingErrCents = 0.0;
                }
                dipCenterSec = std::min(0.032, 0.46 * transSec) + 0.008 * transUnit();
                dipWidthSec = 0.014 + 0.014 * transUnit();
                dipDepthAmt = (p[i].art == RUNS ? 0.065 : 0.088) + (crossed ? 0.038 : 0.0) + 0.045 * transUnit();
                if (crossed) {
                    crossPending = true;
                    crossTriggered = false;
                    pendingTargetString = nextNaturalStr;
                    activeCrossAt = (p[i].art == RUNS && jump <= 3)
                        ? (0.21 + 0.11 * transUnit())
                        : (0.35 + 0.18 * transUnit());
                    const double dir = (pitchTo >= pitchFrom) ? 1.0 : -1.0;
                    const double openCurr = BASS_STRINGS[currentString].openMidi;
                    const double openNext = BASS_STRINGS[nextNaturalStr].openMidi;
                    const double reach = ((p[i].art == RUNS && jump <= 3) ? 0.20 : 0.34) * (0.82 + 0.36 * transUnit());
                    departTarget = std::clamp(pitchFrom + dir * std::min(4.0, reach * jump),
                                              openCurr, openCurr + 16.0);
                    arriveStart  = std::clamp(pitchTo - dir * std::min(4.0, reach * jump),
                                              openNext, openNext + 22.0);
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
            const double anticipSpan = 0.009 + 0.011 * std::min(1.0, nextJump / 12.0);
            if (untilNext > 0.0 && untilNext < anticipSpan && nextJump > 0)
                targetAnticip = 0.12 * (1.0 - untilNext / anticipSpan);
        }
        anticipEase += (targetAnticip > anticipEase ? anticipAttCoeff : anticipRelCoeff) * (targetAnticip - anticipEase);
        crossCatchEnv *= crossCatchDecay;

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
                        ringWasOpen = std::fabs(pitchFrom - BASS_STRINGS[currentString].openMidi) < 0.35;
                        if (!trace && loop > 0) {
                            strings[1 - which] = strings[which];
                            ringLoop = loop;
                            ringing = true;
                            tail = ringWasOpen ? 0.84 : 0.64;
                            tailFade = std::exp(-1.0 / (ssr * (ringWasOpen ? 0.135 : 0.060)));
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
        const double slideSpeedGain = std::clamp(0.55 + pitchMoveSpeed / 38.0, 0.55, 2.20);

        const StringProfile& stringProfile = BASS_STRINGS[currentString];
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
                trillHammerTap = white * 0.0060;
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

        const double vibRelax = 1.0 - 0.58 * slideEnv;
        const double effectiveBend = bendCenter + (bend - bendCenter) * vibRelax;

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
        const double swell = phraseSwell(dur, since);
        const double dip = fingerChangeHuman(slurred, since, dipCenterSec, dipWidthSec, dipDepthAmt);
        const double rock = 1.0 + std::clamp(0.0018 * effectiveBend, -0.03, 0.03);
        const double slideSpeedEase = 1.0 - 0.18 * slideEnv;
        double speed = rock * (0.030 + 0.155 * level) * env * stroke.speed * swell * dip * slideSpeedEase
                     * (1.0 - anticipEase) * (1.0 - 0.10 * crossCatchEnv)
                     * (1.0 + 2.5 * drift) * bowSpeedVariation;
        speed *= bowReversal(strokeArt, since, noteTechnique);

        const double highBetaScale = n.art == PONTICELLO ? 1.0 : (1.0 + 0.25 * std::clamp((stoppedCont - 7.0) / 17.0, 0.0, 1.0));
        const double nomBeta = std::clamp(
            (s.beta > 0.0 ? s.beta : 0.105 + 0.155 * k.bowPosition + bowPositionVariation)
            * stringProfile.bowPosition * highBetaScale * (1.0 + std::clamp(4.0 * drift, -0.12, 0.12)),
            0.04, 0.38);

        const double fNom = 440.0 * std::pow(2.0, (pitch + humanIntonation + effectiveBend / 100.0 - 69.0) / 12.0);
        const double loopEst = std::max(10.0, ssr / fNom);
        const double targetBrLen = loopEst * nomBeta;
        if (brLen <= 0.0 || lastCrossAt == t) brLen = targetBrLen;
        else brLen += brLenCoeff * (targetBrLen - brLen);
        brLen = std::clamp(brLen, std::max(1.5, 0.78 * targetBrLen), std::min(0.42 * loopEst, 1.28 * targetBrLen));
        const double beta = std::clamp(brLen / loopEst, 0.04, 0.42);

        const double catchBoost = (0.42 + 0.36 * s.accent) * std::exp(-age / 0.055);
        const double forceEnv = (lifted || n.art == SPICCATO) ? env : std::max(env, catchBoost);
        const double slideForceEase = 1.0 - 0.10 * slideEnv;
        double force = pluck ? 0.0
                             : (FORCE_LO + 0.52 * k.bowPressure) * s.press * stringProfile.bowPressure
                               * (0.030 + 0.155 * level) / (0.85 * beta)
                               * forceEnv * stroke.force * slideForceEase
                               * (1.0 - 0.85 * anticipEase) * (1.0 - 0.16 * crossCatchEnv)
                               * bowForceVariation * (1.0 + 0.06 * bassWeight)
                               * std::pow(std::min(1.0, 390.0 / fNom), HIGH_EASE);

        if (!pluck && !lifted && env > 0.06 && n.art != STACCATO && n.art != TASTO) {
            // Keep resting strokes above Schelleng F_min without choking Helmholtz slip-stick.
            force = std::max(force, 0.135 * std::fabs(speed) / (0.85 * beta) * env);
        }

        const double bowPull = pluck ? 0.0 : 0.030 * std::clamp(force, 0.0, 1.2) * (0.20 + 0.80 * highPos);
        const double organicPitch = pluck ? 0.0
            : (0.012 * (0.25 + 0.75 * highPos) + 0.016 * slideEnv) * microPitch;
        // Characteristic upright bass pluck pitch-bloom on hard pizzicato attacks.
        const double tension = n.art == PIZZICATO ? (0.03 + 0.09 * n.vel / 127.0) * std::exp(-since / 0.042) : 0.0;
        const double f = 440.0 * std::pow(2.0, (pitch + humanIntonation + tension + bowPull + organicPitch + effectiveBend / 100.0 - 69.0) / 12.0);

        if (trace) {
            if ((t - begin) % 480 == 0 && t < at(p.back().start + p.back().len)) {
                trace->push_back(float(double(t) / sr));
                trace->push_back(float(pitch + humanIntonation + tension + effectiveBend / 100.0));
            }
            continue;
        }

        const double bite = (slurred ? 0.35 * std::exp(-since / 0.018) : (0.64 + s.accent) * std::exp(-age / 0.042))
                          + 0.24 * crossCatchEnv;
        const double grit = std::clamp((k.bowPressure - 0.52) * 2.08, 0.0, 1.0);
        force *= 1.0 + 0.44 * grit * grit;
        if (lifted) {
            const double liftWindow = (n.art == STACCATO || n.art == MARCATO) ? 0.55 : 0.35;
            const double c = std::min(1.0, env / liftWindow);
            force *= c * c;
        }
        strings[which].grip.v0Base = (0.019 * stringProfile.rosin) - 0.008 * grit;

        const double fingerDarken = 1.22 * openBlend
            + std::max(0.76, 0.96 - 0.008 * stoppedCont) * (1.0 - openBlend);
        double nutCutHz = stringProfile.nutCutoffHz * fingerDarken * (0.88 + 0.28 * k.brightness + 0.14 * level);
        if (n.art == PONTICELLO) nutCutHz *= 1.45;
        else if (n.art == TASTO) nutCutHz *= 0.68;
        else if (n.art == PIZZICATO) nutCutHz *= 0.58; // Fleshy finger pad damps high partials into warm upright bloom
        nutCutHz *= 1.0 + 0.0022 * std::clamp(effectiveBend, -40.0, 40.0);
        nutCutHz *= (1.0 - 0.42 * slideEnv) * (1.0 - 0.14 * trillHammerEnv - 0.04 * std::clamp(trillNow / 2.0, 0.0, 1.0));
        nutCutHz *= 1.0 + (0.06 * highNorm + 0.10 * slideEnv) * jitterLp;
        nutCutHz = std::clamp(nutCutHz, 750.0, 0.44 * ssr);
        const double poleNut = std::clamp(std::exp(-2.0 * PI * nutCutHz / ssr), 0.03, 0.86);

        const double brCutHz = std::clamp(n.art == PONTICELLO ? 17500.0 : 9600.0, 4500.0, 0.46 * ssr);
        const double poleBr = std::clamp(std::exp(-2.0 * PI * brCutHz / ssr), 0.01, 0.52);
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
        const double slideDrive = pluck ? 0.45 : std::clamp(bowAct + 0.25, 0.25, 1.25);

        // Smooth raw pluck edge with fleshy finger-pad LP for warm upright bass pizzicato.
        const double hitRaw = pluck ? pluckExcitation(n.art, n.vel, since * sr, loop / os, soft, noteTechnique) : 0.0;
        const double fleshPole = std::exp(-2.0 * PI * (750.0 + 950.0 * n.vel / 127.0) / sr);
        fleshLp = (1.0 - fleshPole) * hitRaw + fleshPole * fleshLp;
        const double hit = (n.art == PIZZICATO) ? fleshLp : hitRaw;

        const double spiccatoTap = (n.art == SPICCATO && since < 0.008)
            ? white * 0.010 * (0.4 + 0.6 * n.vel / 127.0) * std::sin(PI * since / 0.008)
            : 0.0;
        const double hairIntoString = (!pluck && force > 1e-6)
            ? rosinBand * (0.0035 + 0.012 * highNorm + 0.0035 * bassWeight + 0.020 * grit + 0.005 * crossCatchEnv) * bowAct * s.noise
            : 0.0;
        const double stringWoundScale = 1.50 - 0.16 * currentString;
        const double fingerScrape = (slideEnv > 0.01)
            ? slideScrapeBand * (0.011 * slideEnv * slideSpeedGain * stringWoundScale * slideDrive)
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
        if (fingerImpulseOnNote && sinceChange < 0.0065) {
            const double tapShape = std::sin(PI * sinceChange / 0.0065);
            const double runBoost = (n.art == RUNS) ? 1.35 : (pluck ? 1.15 : 0.45);
            const double velScale = 0.35 + 0.65 * level;
            const double amp = (fingerAction > 0 ? 0.018 : 0.012) * runBoost * velScale;
            fingerHit = slideScrapeBand * amp * tapShape;
            // Subtle low-mid ebony fingerboard thud rather than harsh high-band static.
            fingerDirectTap = 0.0048 * fingerTapBand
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
                nutGain *= (fingerAction > 0 ? 0.968 : 0.980);
            nutGain = std::max(0.945, nutGain - 0.008 * slideEnv - 0.007 * trillHammerEnv);
        }
        const double musJitter = (0.010 + 0.026 * highPos + 0.020 * bite + 0.020 * slideEnv)
                               * jitterLp * std::min(s.noise, 1.45);

        double subY0 = 0.0, subY1 = 0.0;
        for (int sub = 0; sub < os; ++sub) {
            const double whiteSub = (sub == 0) ? white : noise();
            const double grain = (0.7 * hiss + 0.3 * whiteSub)
                               * (0.015 + 0.042 * highPos + 0.009 * bassWeight + 0.22 * grit)
                               * std::min(s.noise, 1.65) * (1.0 + 0.95 * bite);
            double sy = strings[which].run(loop, beta, poleNut, nutGain, poleBr, gainBr, dispA,
                                           speed, force, grain, musJitter,
                                           (hit + spiccatoTap + trillHammerTap + fingerHit + hairIntoString) / os,
                                           fingerScrape / os, ssr);
            if (ringing) {
                if (lastCrossAt > 0 && sinceCross < 0.13)
                    sy *= 1.0 - 0.45 * std::exp(-sinceCross / 0.018);
                const double oldRingGain = ringWasOpen ? 0.9965 : 0.980;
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

        const double rawToneScale = std::pow(1.0 - 0.38 * highNorm, 2.0);
        const double tonePitchScale = pluck ? (0.58 + 0.42 * rawToneScale)
                                            : (n.art == PONTICELLO ? (0.30 + 0.70 * rawToneScale) : rawToneScale);

        const double stringRegister = std::clamp((pitch - 24.0) / 38.0, 0.0, 1.0);
        const double cut = std::clamp((3800.0 + 2600.0 * stringRegister
                                     + 2200.0 * k.brightness * (0.25 + 0.75 * level))
                                     * stringProfile.spectralCut * s.bright, 1150.0, 0.46 * sr);
        const double c = std::exp(-2.0 * PI * cut / sr);
        tone = (1.0 - c) * yString + c * tone;
        double y = tone * tonePitchScale + fingerDirectTap;

        if (!pluck && force > 1e-6) {
            const double slipW = strings[which].grip.slipping ? 1.0 : 0.55;
            const double rosinGain = 0.0110 * (1.0 + 0.42 * highNorm + 0.12 * bassWeight + 1.3 * grit * grit + 0.35 * crossCatchEnv) * slipW;
            const double woodGain  = 0.0250 * (1.0 + 0.34 * highNorm + 0.22 * bassWeight + 0.75 * bite);
            const double bowNoise = (rosinBand * rosinGain + woodBand * woodGain)
                                  * (1.0 + 0.70 * bite) * s.noise * bowAct * textureVariation;
            y += bowNoise;
        }
        if (slideEnv > 0.01) {
            y += slideScrapeBand * (0.0075 * slideEnv * slideSpeedGain * stringWoundScale * slideDrive);
        }
        if (n.art == PIZZICATO && since < 0.008) {
            const double pluckPad = std::sin(PI * since / 0.008);
            y += 0.0065 * fingerTapBand * (0.35 + 0.65 * n.vel / 127.0) * pluckPad;
        }

        if (n.art == SORDINO) {
            const double muteCoeff = std::exp(-2.0 * PI * 920.0 / sr);
            mute = (1.0 - muteCoeff) * y + muteCoeff * mute;
            y = 0.84 * mute;
        }
        if (n.art == COLLEGNO && since < 0.006)
            y += hiss * 0.15 * n.vel / 127.0;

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