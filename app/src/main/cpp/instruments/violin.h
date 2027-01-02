// VIOLIN: its acoustic identity. Per-articulation values, crisp bow/string rosin friction,
// string losses by register, stiffness dispersion, damped torsion, open-string sympathy,
// phase-coherent bridge radiation, corpus resonances and radiant bridge hill.
// Playing techniques live in articulations/bowed_strings.h.
#pragma once
#include "../articulations/bowed_strings.h"
namespace wspo {
const Style STYLE[15] = {
    {.032,.10,1,0.18,.6,0,1.02,1.02,1.05,.95},  // SUSTAIN: crisp catch, singing body
    {.024,.09,1,0.08,.8,0,1.00,1.00,0.85,.95},  // LEGATO
    {.038,.12,1,0.15,1.25,0,1.02,1.02,1.05,.95},// VIBRATO
    {.007,.035,.42,.55,0,0,1.18,1.12,1.5,.97},  // STACCATO
    {.003,.02,.16,.95,0,0,1.02,1.20,2.8,.99},   // SPICCATO
    {.014,.05,.85,.32,.4,0,1.04,1.04,1.25,.95}, // DETACHE
    {.005,.07,.75,1.1,.9,0,1.32,1.18,2.1,.95},  // MARCATO
    {.001,.02,0,0,0,0,1,.72,0,.994},            // PIZZICATO
    {.075,.14,1,0,.7,0,.9,.26,.55,.95},         // SORDINO
    {.018,.07,1,.25,0,0,1.12,1.04,2.4,.95},     // TREMOLO
    {.022,.07,1,0,0,0,1.02,1.02,1.05,.95},      // TRILL
    {.006,.028,.95,.20,0,0,1.08,1.08,1.05,.95}, // RUNS
    {.001,.02,0,0,0,0,1,1.2,0,.96},             // COLLEGNO
    {.038,.09,1,0.12,.5,.065,1.35,1.9,2.8,.95}, // PONTICELLO
    {.075,.13,1,0,.7,.28,.75,.34,.55,.95}};     // TASTO

constexpr double BODY_GAIN = 0.66, FORCE_LO = 0.052, HIGH_EASE = 0.80;
constexpr Technique VIOLIN_TECHNIQUE = {0.06, 0.09, 6.5, 7.5, 0.13, 0.06, 0.34, 1.3, 196, 3.2};

// Distinct open-string identities. Higher lpHz keeps the bowed sawtooth corner
// genuinely sharp and stringy instead of rolling off into a woodwind tone.
struct StringProfile {
    double lpHz;          // reflection lowpass corner in Hz (sample-rate independent)
    double spectralCut;   // radiation-side brightness multiplier
    double bowPressure;   // relative normal bow pressure
    double bowPosition;   // relative bow-to-bridge distance (beta multiplier)
    double torsionShare;  // fraction of friction impulse entering torsional waves
    double rosin;         // relative Stribeck knee velocity scale
    double dispersion;    // 1st-order allpass stiffness coefficient (negative = sharp partials)
    double decayRate;     // effective loop-loss rate constant (higher = faster decay)
};
constexpr StringProfile VIOLIN_STRINGS[4] = {
    {  6500.0, 0.92, 1.055, 1.032, 0.15, 1.06, -0.028, 5.6 }, // G: wound, warm, woody bite
    {  7600.0, 0.96, 1.028, 1.016, 0.16, 1.02, -0.022, 5.2 }, // D: wound, resonant rich core
    {  8800.0, 1.01, 1.000, 1.000, 0.17, 1.00, -0.018, 4.9 }, // A: balanced singing clarity
    { 10500.0, 1.08, 0.968, 0.974, 0.19, 0.95, -0.036, 4.6 }  // E: plain steel, crisp silver sheen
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

// Broad, low-Q biquad filters for body contour and noise coloring.
struct ViolinPeak {
    double b0, b1, b2, a1, a2;
    double x1 = 0, x2 = 0, y1 = 0, y2 = 0;
    ViolinPeak(double f, double db, double q, double sr) {
        f = std::min(f, sr * 0.45);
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
        f = std::min(f, sr * 0.45);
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

struct ViolinBandPass {
    double b0, b1, b2, a1, a2;
    double x1 = 0, x2 = 0, y1 = 0, y2 = 0;
    ViolinBandPass(double f, double q, double sr) {
        f = std::min(f, sr * 0.45);
        double w = 2.0 * PI * f / sr;
        double c = std::cos(w), alpha = std::sin(w) / (2.0 * q);
        double a0 = 1.0 + alpha;
        b0 = alpha / a0;
        b1 = 0.0;
        b2 = -alpha / a0;
        a1 = (-2.0 * c) / a0;
        a2 = (1.0 - alpha) / a0;
    }
    double run(double x) {
        double y = b0 * x + b1 * x1 + b2 * x2 - a1 * y1 - a2 * y2;
        x2 = x1; x1 = x; y2 = y1; y1 = y;
        return y;
    }
};

// Violin body radiation model:
// Balanced around a crisp, phase-coherent direct bridge path (NO phase-smearing allpasses
// and NO 4 kHz lowpass choke!), colored by A0/B1 corpus resonances, irregular wood modes,
// a radiant 2.4-3.6 kHz bridge hill, and bright, gently decaying upper plate modes.
inline std::vector<Mode> bodyModes(int ch, double r) {
    const double side = ch == 0 ? -1.0 : 1.0;
    std::vector<Mode> modes;
    auto add = [&](double f, double q, double gain, double panBias = 0.0, double detune = 0.0020) {
        if (f >= r * 0.44) return;
        modes.emplace_back(f * (1.0 + side * detune), q, gain * (1.0 + side * panBias), r);
    };

    // Signature modes: warm and present without booming like a flute/clarinet tube.
    add(278,  8.6,  0.36, -0.05, 0.0018); // A0: f-hole / cavity air resonance
    add(408, 13.0,  0.050, 0.02, 0.0022); // CBR: weak radiator
    add(472, 11.0,  0.34, -0.05, 0.0020); // B1-
    add(548, 10.2,  0.40,  0.04, 0.0022); // B1+

    // Irregular mid-body corpus modes (mixed Qs, alternating polarities) for spruce/maple grain.
    add(635,  14.5, -0.088, -0.07, 0.0024);
    add(724,  11.5,  0.102,  0.06, 0.0021);
    add(832,  16.0, -0.080, -0.05, 0.0025);
    add(955,  13.5,  0.095,  0.07, 0.0020);
    add(1088, 10.5,  0.118, -0.04, 0.0024);
    add(1210, 17.5, -0.084,  0.06, 0.0022);
    add(1335, 11.5,  0.112, -0.06, 0.0023);
    add(1470, 18.0, -0.078,  0.05, 0.0025);
    add(1620, 14.5,  0.090, -0.07, 0.0020);
    add(1785, 19.0, -0.072,  0.07, 0.0023);
    add(1960, 13.0,  0.088, -0.05, 0.0021);

    // Radiant vocal bridge hill: primary singing projection and violin edge.
    add(2420,  1.50, 0.46,  0.05, 0.0019);  // broad bridge hill
    add(3050,  2.40, 0.22,  0.08, 0.0022);  // upper bridge arch / presence
    add(3260, 17.0, -0.062, -0.06, 0.0025); // natural inter-mode texture
    add(3650,  3.20, 0.145, 0.06, 0.0020);  // bridge rocking brilliance

    // Crisp upper plate modes extending cleanly to 12 kHz for stringy sheen & bow edge.
    Noise random{uint32_t(0x6C39u + ch * 1291u)};
    for (double f = 3980.0; f < std::min(12000.0, r * 0.43); f *= 1.125) {
        const double env = std::pow(3980.0 / f, 0.72);
        const double gain = (0.040 * env) * (0.80 + 0.40 * (random() + 1.0) * 0.5);
        const double freq = f * (1.0 + side * 0.0016 + 0.0022 * random());
        const double q = 16.0 + 11.0 * std::log2(f / 3900.0) + 2.5 * random();
        const double polarity = random() < 0.0 ? -1.0 : 1.0;
        modes.emplace_back(freq, std::max(8.0, q), polarity * gain, r);
    }
    return modes;
}

struct Body {
    Delay open[2][4];
    double soft[2][4] = {}, openLength[4], openGain[4], openCoeff[4];
    double openDcX[2] = {}, openDcY[2] = {};
    double before[2] = {}, high[2] = {}, lowMid[2] = {};
    std::vector<ViolinPeak> contour[2];
    std::vector<Mode> modes[2];
    ViolinHighPass directLowCut[2];
    double h, lowMidCoeff, openDcPole;

    explicit Body(int sr)
        : directLowCut{ViolinHighPass(235.0, 0.707, sr), ViolinHighPass(235.0, 0.707, sr)},
          h(std::exp(-2.0 * PI * 155.0 / sr)),
          lowMidCoeff(1.0 - std::exp(-2.0 * PI * 1650.0 / sr)),
          openDcPole(std::exp(-2.0 * PI * 60.0 / sr)) {
        constexpr double openRt60[4] = {2.40, 2.20, 2.00, 1.70};
        constexpr double openDampHz[4] = {3600.0, 4200.0, 5000.0, 6200.0};
        for (int i = 0; i < 4; ++i) {
            const double fi = midiHz(55 + 7 * i);
            const double a = 1.0 - std::exp(-2.0 * PI * openDampHz[i] / sr);
            const double p = 1.0 - a;
            const double w = 2.0 * PI * fi / sr;
            const double lpPhase = std::atan2(p * std::sin(w), 1.0 - p * std::cos(w)) / w;
            openCoeff[i] = a;
            openLength[i] = std::max(2.0, sr / fi - lpPhase);
            openGain[i] = std::pow(10.0, -3.0 / (openRt60[i] * fi));
        }
        for (int ch = 0; ch < 2; ++ch) {
            modes[ch] = bodyModes(ch, sr);
            contour[ch].emplace_back(860,   -0.80, 0.85, sr); // prevents hollow boxy mid
            contour[ch].emplace_back(1220,   0.90, 0.68, sr); // warm wooden formant
            contour[ch].emplace_back(1780,  -0.55, 0.90, sr); // keeps upper mids clear
            contour[ch].emplace_back(2520,   1.40, 0.72, sr); // radiant bridge-hill lift
            contour[ch].emplace_back(4400,   0.60, 0.85, sr); // crisp bowed-string rosin sheen
            contour[ch].emplace_back(7800,  -1.00, 0.80, sr); // subtle tame, never muffled
            contour[ch].emplace_back(11200, -2.20, 0.75, sr); // gentle natural air taper
        }
    }

    void process(std::vector<float>& m) {
        for (size_t i = 0; i < m.size(); ++i) {
            const int c = int(i & 1);
            double x = m[i];

            const double symIn = x - openDcX[c] + openDcPole * openDcY[c];
            openDcX[c] = x;
            openDcY[c] = symIn;

            double ring = 0.0;
            for (int j = 0; j < 4; ++j) {
                const double d = open[c][j].read(openLength[j]);
                soft[c][j] += openCoeff[j] * (d - soft[c][j]);
                open[c][j].write(float(0.0028 * symIn + openGain[j] * soft[c][j]));
                ring += d;
            }
            x += ring;

            // Keep the direct bridge path bright, crisp, and phase-coherent (no LP choke!).
            // That phase-locked sawtooth edge is what separates a violin from a woodwind.
            high[c] = h * (high[c] + x - before[c]);
            before[c] = x;
            lowMid[c] += lowMidCoeff * (x - lowMid[c]);
            const double direct = 0.68 * x + 0.13 * high[c] + 0.09 * (x - lowMid[c]);
            double y = directLowCut[c].run(direct);

            for (auto& mode : modes[c]) y += mode.run(x);
            for (auto& band : contour[c]) y = band.run(y);
            m[i] = float(BODY_GAIN * y);
        }
    }
};

// Crisper Stribeck rosin friction curve (static 1.25 falling to 0.30, sharper knee v0 = 0.105):
// produces a true snapped Helmholtz sawtooth corner instead of a rounded flute-like wave.
struct Friction {
    bool slipping = false;
    double v0 = 0.105;
    double run(double dv, double force, double grain = 0.0) {
        const double mus = 1.25;
        const double mud = std::clamp(0.30 * (1.0 + 0.60 * grain), 0.15, 0.52);
        const double vEff = std::max(0.02, v0 * (1.0 + 0.22 * grain));
        const double s = std::fabs(dv);
        if (!slipping && s <= force * mus) return dv;
        const double c = s - force * mud;
        const double disc = (vEff - c) * (vEff - c) - 4.0 * vEff * (force * mus - s);
        if (disc >= 0.0) {
            const double u = (c - vEff + std::sqrt(disc)) * 0.5;
            if (u > 0.0) { slipping = true; return std::copysign(s - u, dv); }
        }
        slipping = false;
        return dv;
    }
};

struct String {
    Delay neck, bridge, twistNeck, twistBridge;
    double lp = 0.0;
    double twLpB = 0.0, twLpN = 0.0;
    double dispX1 = 0.0, dispY1 = 0.0;
    Friction grip;
    double torsionShare = 0.17;
    double dispCoeff = -0.022;

    // 4-point cubic Lagrange fractional delay read (strictly passive <= 0 dB across 0..1).
    static inline double readCubic(const Delay& d, double delay) {
        if (delay < 2.0) return d.read(std::max(1.0, delay));
        const int idx = int(std::floor(delay));
        const double t = delay - idx;
        const double y0 = d.b[(d.w - (idx - 1)) & 4095];
        const double y1 = d.b[(d.w - idx) & 4095];
        const double y2 = d.b[(d.w - (idx + 1)) & 4095];
        const double y3 = d.b[(d.w - (idx + 2)) & 4095];
        const double c0 = -t * (t - 1.0) * (t - 2.0) * (1.0 / 6.0);
        const double c1 =  (t + 1.0) * (t - 1.0) * (t - 2.0) * 0.5;
        const double c2 = -(t + 1.0) * t * (t - 2.0) * 0.5;
        const double c3 =  (t + 1.0) * t * (t - 1.0) * (1.0 / 6.0);
        return c0 * y0 + c1 * y1 + c2 * y2 + c3 * y3;
    }

    static double allpassPhaseDelay(double a, double w) {
        if (w < 1e-6) return (1.0 - a) / (1.0 + a);
        return 1.0 - (2.0 / w) * std::atan2(a * std::sin(w), 1.0 + a * std::cos(w));
    }

    static void stretch(Delay& d, double from, double to) {
        if (from <= 1.0 || to <= 1.0) return;
        const Delay old = d;
        const int count = std::min(4000, int(to) + 8);
        for (int i = 1; i <= count; ++i) d.b[(d.w - i) & 4095] = float(readCubic(old, std::max(1.0, i * from / to)));
    }

    void retune(double from, double to, double beta) {
        stretch(neck, from * (1.0 - beta), to * (1.0 - beta));
        stretch(bridge, from * beta, to * beta);
        stretch(twistNeck, from * (1.0 - beta) / 5.2, to * (1.0 - beta) / 5.2);
        stretch(twistBridge, from * beta / 5.2, to * beta / 5.2);
    }

    double run(double loop, double beta, double pole, double twCoeff, double gain,
               double bow, double force, double grain, double hit) {
        const double bLen = std::max(1.5, loop * beta);
        const double nLen = std::max(1.5, loop * (1.0 - beta));
        const double in = readCubic(bridge, bLen);

        lp = (1.0 - pole) * gain * in + pole * lp;
        const double dispOut = dispCoeff * lp + dispX1 - dispCoeff * dispY1;
        dispX1 = lp;
        dispY1 = dispOut;

        const double br = -dispOut;
        const double nut = -readCubic(neck, nLen);

        // Damped torsional waves add subtle authentic bow grit without metallic ring.
        const double rawTb = readCubic(twistBridge, std::max(1.5, bLen / 5.2));
        const double rawTn = readCubic(twistNeck, std::max(1.5, nLen / 5.2));
        twLpB += twCoeff * (rawTb - twLpB);
        twLpN += twCoeff * (rawTn - twLpN);
        const double tb = -0.62 * twLpB;
        const double tn = -0.62 * twLpN;

        double add = 0.0, twist = 0.0;
        if (force > 1e-6) {
            add = grip.run(bow - (br + nut + tb + tn), force, grain);
            if (grip.slipping) add *= 1.0 + 0.55 * grain; // rosin bite while sliding
            twist = torsionShare * add;
            add *= (1.0 - torsionShare);
        } else {
            grip.slipping = false;
        }

        neck.write(float(br + add + hit));
        bridge.write(float(nut + add + hit));
        twistNeck.write(float(tb + twist));
        twistBridge.write(float(tn + twist));

        // Crisp Helmholtz velocity/force signal at the bridge (keeps sawtooth edge intact!).
        return 0.90 * in + 0.10 * lp;
    }
};

// One bowed line: a single note, or a slurred chain that shares bow, vibrato and string.
struct Offline { int push(float, float) { return 0; } double expression() const { return -1; } };
template <class Live = Offline>
void phrase(std::vector<float>& out, int sr, const std::vector<N>& p, int bpm, const float* k,
                   const int* curve, int curveCount, Live* live = nullptr, std::vector<float>* trace = nullptr) {
    auto at = [&](int step) { return size_t((long long)step * sr * 15 / bpm); };
    size_t begin = at(p[0].start), total = at(p.back().start + p.back().len) + sr * 6 / 10, i = 0;

    // 2x oversampling inside the nonlinear bowed-string loop removes harsh aliasing
    // while keeping the actual Helmholtz edge sharp and sparkling.
    const int os = sr <= 96000 ? 2 : 1;
    const double effSr = double(sr) * os;
    const double twCoeff = 1.0 - std::exp(-2.0 * PI * 2800.0 / effSr);

    String strings[2];
    int which = 0;
    Noise noise{uint32_t(p[0].midi * 7919 + p[0].start * 31 + 1)};
    double pitch = p[0].midi, pitchFrom = pitch, pitchTo = pitch;
    size_t pitchTransitionStart = begin;
    double pitchTransitionFrames = 0.0;
    double level = -1.0, tone = 0.0, low = 0.0, hiss = 0.0;
    double drift = 0.0, driftSmooth = 0.0;
    double loop = 0.0, ringLoop = 0.0, pan = p[0].pan;
    bool ringing = false;
    double tail = 0.0, tailFade = 1.0, lastBeta = 0.14, lastPole = 0.5, lastGain = 0.985;
    double mute1 = 0.0, mute2 = 0.0, fingerTap = 0.0;
    double prevSpeed = 0.0, prevForce = 0.0, prevLoop = 0.0, prevBeta = 0.14;
    double prevRawOut = 0.0, prevRawOut2 = 0.0;
    bool havePrev = false;
    size_t changed = 0;
    bool crossed = false;

    const double hissCoeff = 1.0 - std::exp(-2.0 * PI * 4200.0 / sr);
    const double driftCoeff = 1.0 - std::exp(-1.0 / (sr * 0.45));
    const double driftSmoothCoeff = 1.0 - std::exp(-1.0 / (sr * 0.12));
    const double bendCoeff = 1.0 - std::exp(-1.0 / (sr * 0.0056));
    const double exprCoeff = 1.0 - std::exp(-1.0 / (sr * 0.011));
    const double levelCoeff = 1.0 - std::exp(-1.0 / (sr * 0.050));
    const double panCoeff = 1.0 - std::exp(-1.0 / (sr * 0.011));
    const double lowCoeff = 1.0 - std::exp(-2.0 * PI * 850.0 / sr);
    const double muteCoeff = 1.0 - std::exp(-2.0 * PI * 2100.0 / sr);
    const double fingerTapCoeff = 1.0 - std::exp(-2.0 * PI * 720.0 / sr);
    // High-band rosin filters (not mid-band wind breath!).
    ViolinBandPass attackChuff(3200.0, 1.05, sr);
    ViolinBandPass rosinAir(4600.0, 0.80, sr);
    ViolinPeak muteDip(1150.0, -3.5, 1.6, sr);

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
        textureVariation = 0.95 + 0.10 * unit();
        contactVariation = 0.90 + 0.20 * unit();
    };
    varyGesture(p[0]);

    std::vector<std::vector<float>> curves;
    for (auto& n : p) curves.push_back(n.points ? std::vector<float>(n.bend, n.bend + 2 * n.points)
        : autoBend(n.midi, n.start, live ? 64 : n.len, n.art, bpm, k[2], k[3]));
    long long releaseAt = -1;
    double soft = 0.0;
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
            pitchFrom = pitch;
            pitchTo = p[i].midi;
            pitchTransitionStart = t;
            if (cleanSlur(k[7])) {
                if (!trace && loop > 0.0) {
                    strings[1 - which] = strings[which];
                    ringLoop = loop;
                    ringing = true;
                    tail = crossed ? 0.82 : 0.42;
                    tailFade = std::exp(-1.0 / (sr * (crossed ? 0.095 : 0.025)));
                    strings[which].retune(loop, loop * std::pow(2.0, (pitch - pitchTo) / 12.0), lastBeta);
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
        strings[which].dispCoeff = stringProfile.dispersion;

        Style s = STYLE[n.art];
        s.bright *= textureVariation;
        s.noise *= textureVariation;
        if (s.beta > 0.0) s.beta = std::clamp(s.beta + bowPositionVariation, 0.025, 0.45);

        const double since = double(t - at(n.start)) / sr;
        const double age = double(t - begin) / sr;
        const double dur = double(at(n.start + n.len) - at(n.start)) / sr;
        const bool pluck = isPlucked(n.art), last = i + 1 == p.size(), slurred = i > 0;

        const double white = noise();
        hiss += hissCoeff * (white - hiss);
        drift += driftCoeff * (noise() - drift);
        driftSmooth += driftSmoothCoeff * (drift - driftSmooth);
        const double bowWander = std::clamp(driftSmooth * 18.0, -0.025, 0.025);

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
                pitch += 0.011 * std::sin(PI * std::clamp(progress, 0.0, 1.0));
            if (progress >= 1.0) { pitch = pitchTo; pitchTransitionFrames = 0.0; }
        } else {
            pitch = goal;
        }

        const double length = dur > 0.0 ? dur : 1.0;
        if ((t & 31) == 0)
            cents = curveAt(curves[i].data(), int(curves[i].size() / 2),
                live ? (since < 8.0 ? since : 4.0 + std::fmod(since - 4.0, 4.0)) / 8.0
                     : std::min(1.0, since / length));
        bend += (cents - bend) * bendCoeff;
        const double tension = n.art == PIZZICATO ? 0.12 * std::exp(-since / 0.035) : 0.0;
        const double f = 440.0 * std::pow(2.0, (pitch + tension + bend / 100.0 - 69.0) / 12.0);
        if (trace) {
            if ((t - begin) % 480 == 0 && t < at(p.back().start + p.back().len)) {
                trace->push_back(float(double(t) / sr));
                trace->push_back(float(pitch + tension + bend / 100.0));
            }
            continue;
        }

        while (e + 1 < expr.size() && expr[e + 1].first <= t) ++e;
        double x = expr.empty() ? 96.0 : double(expr[e].second);
        if (e + 1 < expr.size() && t > expr[e].first)
            x += (expr[e + 1].second - x) * double(t - expr[e].first) / double(expr[e + 1].first - expr[e].first);
        if (live && live->expression() >= 0) x = live->expression() * 96.0;
        express += (x / 96.0 - express) * exprCoeff;

        const double want = (n.vel / 127.0) * (0.3 + 0.7 * k[0]) * express;
        level = level < 0.0 ? want : level + (want - level) * levelCoeff;

        const double stopAt = bowStopTime(n.art, s, dur, live != nullptr, releaseAt >= 0,
                                          double(releaseAt - (long long)at(n.start)) / sr, noteTechnique);
        const bool lifted = last && since > stopAt;
        const double env = bowEnvelope(n.art, s, STYLE[p[0].art].att, n.vel, age, since, stopAt, lifted, noteTechnique);
        const Stroke stroke = bowStroke(n.art, since, dur, noteTechnique);
        const double swell = phraseSwell(dur, since), dip = fingerChange(slurred, since);

        const double rockSpeed = 1.0 + std::clamp(0.0045 * bend, -0.09, 0.09);
        const double rockPress = 1.0 + std::clamp(0.0020 * bend, -0.045, 0.045);
        double speed = rockSpeed * (0.03 + 0.175 * level) * env * stroke.speed * swell * dip
                     * (1.0 + bowWander) * bowSpeedVariation;
        speed *= bowReversal(n.art, since, noteTechnique);

        // Dynamic bow contact point (beta): closer to bridge at ff for singing focus.
        constexpr int openMidi[4] = {55, 62, 69, 76};
        const double stoppedFrac = std::clamp(double(n.midi - openMidi[stringIndex]) / 24.0, 0.0, 1.0);
        const double dynBetaScale = 1.13 - 0.27 * std::clamp(level, 0.0, 1.1);
        const double stopBetaScale = 1.0 + 0.13 * stoppedFrac * stoppedFrac;
        double beta = (s.beta > 0.0 ? s.beta : (0.095 + 0.15 * k[5] + bowPositionVariation))
                    * stringProfile.bowPosition * dynBetaScale * stopBetaScale
                    * (1.0 + std::clamp(1.8 * bowWander, -0.08, 0.08));
        beta = std::clamp(beta, s.beta > 0.0 ? 0.025 : 0.042, 0.42);

        // Real violin bow physics: bow force engages *ahead* of speed at onset so rosin grabs
        // the string crisply right away instead of fading in like breath.
        const double forceCatch = (n.art == TASTO || n.art == SORDINO)
            ? env
            : std::max(env, std::min(1.0, age / 0.009) * (lifted ? env : 1.0));
        double force = pluck ? 0.0 : (FORCE_LO + 0.60 * k[4]) * s.press * stringProfile.bowPressure
                       * (0.03 + 0.175 * level) / (0.85 * beta)
                       * forceCatch * stroke.force * bowForceVariation * rockPress
                       * std::pow(std::min(1.0, 620.0 / f), HIGH_EASE);

        const double bite = slurred ? 0.42 * std::exp(-since / 0.011)
                                    : (0.75 + s.accent) * std::exp(-age / 0.022);
        const double grit = std::clamp((k[4] - 0.5) * 2.0, 0.0, 1.0);
        const double grain = hiss * (0.012 + 0.22 * grit) * std::min(s.noise, 1.6) * (1.0 + bite);
        force *= 1.0 + 0.50 * grit * grit;
        if (lifted) {
            const double c = std::min(1.0, env / 0.30);
            force *= c * c;
        }
        strings[which].grip.v0 = std::max(0.025, (0.105 * stringProfile.rosin) - 0.065 * grit);

        // Wide, sample-rate-invariant reflection bandwidth so upper harmonics stay alive & stringy.
        const double stringRegister = std::clamp((n.midi - 55.0) / 38.0, 0.0, 1.0);
        const double vibDamp = 1.0 - 0.012 * std::clamp(std::fabs(bend) / 30.0, 0.0, 1.0);
        double lpHz = stringProfile.lpHz * (0.85 + 0.34 * k[6]) * (0.88 + 0.26 * level) * vibDamp;
        if (pluck) lpHz *= 1.25;
        if (n.art == PONTICELLO) lpHz *= 1.30;
        lpHz = std::clamp(lpHz, 2600.0, effSr * 0.42);
        const double pole = std::exp(-2.0 * PI * lpHz / effSr);

        const double o = 2.0 * PI * f / effSr;
        const double lpDelay = std::atan2(pole * std::sin(o), 1.0 - pole * std::cos(o)) / o;
        const double dispDelay = String::allpassPhaseDelay(stringProfile.dispersion, o);
        loop = std::max(6.0, effSr / f - lpDelay - dispDelay);

        const double sinceChange = changed ? double(t - changed) / sr : 1.0;
        const double baseGain = std::exp(-stringProfile.decayRate / std::max(120.0, f));
        const double bowGain = sinceChange < 0.007 ? baseGain * 0.96 : baseGain;
        const double loopGain = (pluck || lifted) ? pluckRing(n.art, f, noteTechnique) : bowGain;
        const double hitBase = pluck ? pluckExcitation(n.art, n.vel, since * sr, loop / os, soft, noteTechnique) : 0.0;

        // Crisp woody finger-drop tap & high-band bow-hair attack catch injected into the string.
        fingerTap += fingerTapCoeff * ((sinceChange < 0.003 ? white * 0.012 * level : 0.0) - fingerTap);
        const double chuffRaw = attackChuff.run(white);
        const double chuff = pluck ? 0.0 : chuffRaw * (0.0038 * bite * std::min(1.6, force * 2.4) * s.noise);
        const double hit = hitBase + fingerTap + chuff;

        if (!havePrev) {
            prevSpeed = speed; prevForce = force; prevLoop = loop; prevBeta = beta;
            havePrev = true;
        }

        double y = 0.0;
        if (os == 2) {
            const double y0 = strings[which].run(
                0.5 * (prevLoop + loop), 0.5 * (prevBeta + beta), pole, twCoeff, loopGain,
                0.5 * (prevSpeed + speed), 0.5 * (prevForce + force), grain, hit);
            const double y1 = strings[which].run(
                loop, beta, pole, twCoeff, loopGain,
                speed, force, grain, 0.0);
            y = 0.25 * prevRawOut + 0.50 * y0 + 0.25 * y1;
            prevRawOut = y1;
        } else {
            y = strings[which].run(loop, beta, pole, twCoeff, loopGain, speed, force, grain, hit);
        }

        if (ringing) {
            if (crossed) y *= 1.0 - 0.52 * std::exp(-sinceChange / 0.015);
            const double rLoop = ringLoop;
            double rOut = 0.0;
            if (os == 2) {
                const double r0 = strings[1 - which].run(rLoop, lastBeta, lastPole, twCoeff, lastGain, 0.0, 0.0, 0.0, 0.0);
                const double r1 = strings[1 - which].run(rLoop, lastBeta, lastPole, twCoeff, lastGain, 0.0, 0.0, 0.0, 0.0);
                rOut = 0.25 * prevRawOut2 + 0.50 * r0 + 0.25 * r1;
                prevRawOut2 = r1;
            } else {
                rOut = strings[1 - which].run(rLoop, lastBeta, lastPole, twCoeff, lastGain, 0.0, 0.0, 0.0, 0.0);
            }
            y += tail * rOut;
            tail *= tailFade;
            if (tail < 1e-5) ringing = false;
        }

        lastBeta = beta;
        lastPole = pole;
        lastGain = std::min(0.996, baseGain);
        prevSpeed = speed; prevForce = force; prevLoop = loop; prevBeta = beta;

        // Open, radiant radiation bandwidth: keeps bowed-string sparkle alive up past 10 kHz.
        double cut = (8200.0 + 3000.0 * stringRegister
                    + 2800.0 * k[6] * (0.25 + 0.75 * level))
                    * stringProfile.spectralCut * s.bright;
        if (pluck) cut *= 1.15;
        cut = std::clamp(cut, 2200.0, std::min(18500.0, sr * 0.45));
        const double c = std::exp(-2.0 * PI * cut / sr);
        tone = (1.0 - c) * y + c * tone;
        low += lowCoeff * (tone - low);
        y = n.art == PONTICELLO ? 1.65 * (tone - 0.68 * low) : tone;

        if (n.art == SORDINO) {
            mute1 += muteCoeff * (y - mute1);
            mute2 += muteCoeff * (mute1 - mute2);
            y = 1.42 * muteDip.run(mute2);
        }
        if (n.art == COLLEGNO && since < 0.004)
            y += white * 0.14 * (n.vel / 127.0);

        // Crisp high-frequency rosin friction (tightly gated by slipping and attack catch).
        if (!pluck) {
            const double slipTexture = strings[which].grip.slipping ? 1.0 : 0.20;
            const double proxGain = std::clamp(0.14 / beta, 0.60, 1.95);
            const double rosinNoise = rosinAir.run(white);
            y += rosinNoise * std::sqrt(std::max(0.0, speed * force))
               * (0.0042 + 0.022 * grit * grit) * (0.65 + 1.15 * bite)
               * s.noise * slipTexture * proxGain * textureVariation;
            y += chuff * 0.55;
        }

        y *= (0.35 + 0.65 * express) * (0.2 + 0.8 * k[1]) * (pluck ? 1.38 : 1.0)
           * std::min(1.0, double(total - t) / (0.03 * sr));
        pan += (n.pan - pan) * panCoeff;
        const double angle = std::clamp(pan / 128.0, 0.0, 1.0) * (PI * 0.5);
        const float l = float(y * std::cos(angle) * 1.414);
        const float rr = float(y * std::sin(angle) * 1.414);
        if (!live) { out[2 * t] += l; out[2 * t + 1] += rr; continue; }
        const int state = live->push(l, rr);
        if (state == 2) break;
        if (state == 1 && releaseAt < 0) { releaseAt = (long long)t; total = t + 2 * sr; }
        if (pluck && since > 2.5) break;
    }
}
}