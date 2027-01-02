// VIOLIN: its acoustic identity. Per-articulation values, bow/string friction, string losses by register,
// torsion, dispersion, open-string sympathy, body resonances, spruce-plate diffusion and register-aware
// tonal contour, and the voice that brings them together.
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

constexpr double BODY_GAIN = 0.72, FORCE_LO = 0.048, HIGH_EASE = 0.85;
constexpr Technique VIOLIN_TECHNIQUE = {0.06, 0.09, 6.5, 7.5, 0.13, 0.06, 0.34, 1.3, 196, 3.2};

// Distinct open-string identities. The chosen string is the highest open string
// that can play the pitch within a practical two-octave stopped range.
struct StringProfile {
    double lpHz;          // reflection lowpass corner in Hz (sample-rate independent)
    double spectralCut;   // radiation-side brightness multiplier
    double bowPressure;   // relative normal bow pressure
    double bowPosition;   // relative bow-to-bridge distance (beta multiplier)
    double torsionShare;  // fraction of friction impulse entering torsional waves
    double rosin;         // relative Stribeck transition velocity scale
    double dispersion;    // 1st-order allpass stiffness coefficient (negative = sharp partials)
    double decayRate;     // effective loop-loss rate constant (higher = faster decay)
};
constexpr StringProfile VIOLIN_STRINGS[4] = {
    { 3900.0, 0.90, 1.050, 1.032, 0.14, 1.07, -0.028, 5.8 }, // G: wound, dark, warm, heavier grip
    { 4450.0, 0.95, 1.025, 1.016, 0.15, 1.03, -0.023, 5.4 }, // D: wound, creamy baritone-middle
    { 5150.0, 1.00, 1.000, 1.000, 0.16, 1.00, -0.019, 5.0 }, // A: balanced singing core
    { 6100.0, 1.06, 0.970, 0.976, 0.18, 0.96, -0.038, 4.7 }  // E: plain steel, crisp, bright, singing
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

// Broad, low-Q biquad filters for body contour, direct-path shaping, and noise coloring.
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

struct ViolinLowPass {
    double b0, b1, b2, a1, a2;
    double x1 = 0, x2 = 0, y1 = 0, y2 = 0;
    ViolinLowPass(double f, double q, double sr) {
        f = std::min(f, sr * 0.45);
        double w = 2.0 * PI * f / sr;
        double c = std::cos(w), alpha = std::sin(w) / (2.0 * q);
        double a0 = 1.0 + alpha;
        b0 = (0.5 * (1.0 - c)) / a0;
        b1 = (1.0 - c) / a0;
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

// Short Schroeder allpass used to build high-frequency spruce-plate modal density
// above ~1.8 kHz where a discrete list of modes alone would sound sparse.
struct MicroAllpass {
    std::vector<double> buf;
    size_t idx = 0;
    double g;
    MicroAllpass(int delaySamples, double gain)
        : buf(std::max(2, delaySamples), 0.0), g(gain) {}
    double run(double x) {
        const double d = buf[idx];
        const double y = -g * x + d;
        buf[idx] = x + g * y;
        if (++idx >= buf.size()) idx = 0;
        return y;
    }
};

// Violin body radiation model inspired by measured Italian corpus acoustics:
//   - Strong signature modes: A0 (cavity/f-hole), weak CBR, B1-, and B1+
//   - Irregular, polarity-varied lower/mid corpus modes (600 Hz - 2 kHz)
//   - Broad dual-component bridge hill (2.38 kHz + 2.96 kHz + 3.52 kHz rocking)
//   - Dense, gently decaying upper plate modes with asymmetric stereo directivity
inline std::vector<Mode> bodyModes(int ch, double r) {
    const double side = ch == 0 ? -1.0 : 1.0;
    std::vector<Mode> modes;
    auto add = [&](double f, double q, double gain, double panBias = 0.0, double detune = 0.0022) {
        if (f >= r * 0.44) return;
        const double freq = f * (1.0 + side * detune);
        const double g = gain * (1.0 + side * panBias);
        modes.emplace_back(freq, q, g, r);
    };

    // Main acoustic signature: A0 leans subtly toward the bass-bar side, B1+ projects broadly.
    add(276,  8.8,  0.54, -0.06, 0.0018); // A0: f-hole / cavity air resonance
    add(405, 12.5,  0.065, 0.02, 0.0024); // CBR: weak radiator, subtle wood character
    add(470, 11.2,  0.50, -0.05, 0.0020); // B1-: lower bending/breathing mode
    add(548, 10.2,  0.58,  0.04, 0.0022); // B1+: dominant upper signature mode

    // Irregular mid-body corpus modes with mixed Qs and alternating polarities.
    // Real spruce/maple shells do not space modes geometrically.
    add(632,  14.0, -0.115, -0.08, 0.0025);
    add(718,  10.5,  0.140,  0.06, 0.0022);
    add(824,  15.5, -0.105, -0.05, 0.0026);
    add(945,  13.0,  0.125,  0.08, 0.0020);
    add(1078,  9.5,  0.155, -0.04, 0.0025); // warm wood presence
    add(1196, 17.5, -0.110,  0.07, 0.0022);
    add(1312, 11.0,  0.148, -0.06, 0.0024);
    add(1448, 18.0, -0.095,  0.05, 0.0026);
    add(1595, 14.5,  0.112, -0.07, 0.0020);
    add(1755, 19.5, -0.088,  0.08, 0.0024);
    add(1915, 12.0,  0.105, -0.05, 0.0022);

    // Broad vocal bridge hill (heart of the violin's singing projection).
    add(2380,  1.65, 0.50,  0.05, 0.0020);  // primary bridge hill
    add(2960,  2.85, 0.24,  0.08, 0.0024);  // upper bridge arch
    add(3185, 16.5, -0.072, -0.07, 0.0026); // subtle corpus dip inside hill
    add(3520,  3.50, 0.165, 0.06, 0.0022);  // bridge rocking / upper filter

    // Increasing high-frequency modal density with smooth natural rolloff.
    Noise random{uint32_t(0x6C39u + ch * 1291u)};
    for (double f = 3880.0; f < std::min(10800.0, r * 0.43); f *= 1.115) {
        const double env = std::pow(3880.0 / f, 0.96);
        const double gain = (0.044 * env) * (0.78 + 0.44 * (random() + 1.0) * 0.5);
        const double freq = f * (1.0 + side * 0.0018 + 0.0025 * random());
        const double q = 17.0 + 13.0 * std::log2(f / 3800.0) + 3.0 * random();
        const double polarity = random() < 0.0 ? -1.0 : 1.0;
        modes.emplace_back(freq, std::max(8.0, q), polarity * gain, r);
    }
    return modes;
}

struct Body {
    Delay open[2][4];
    double soft[2][4] = {}, openLength[4], openGain[4], openCoeff[4];
    double openDcX[2] = {}, openDcY[2] = {};
    std::vector<ViolinPeak> contour[2];
    std::vector<Mode> modes[2];
    ViolinHighPass directLowCut[2];
    ViolinLowPass directHighCut[2];
    ViolinHighPass plateHp[2];
    MicroAllpass plateAp1[2], plateAp2[2];
    ViolinLowPass airRoll[2];
    double openDcPole;

    explicit Body(int sr)
        : directLowCut{ViolinHighPass(245.0, 0.707, sr), ViolinHighPass(245.0, 0.707, sr)},
          directHighCut{ViolinLowPass(4200.0, 0.68, sr), ViolinLowPass(4200.0, 0.68, sr)},
          plateHp{ViolinHighPass(1750.0, 0.707, sr), ViolinHighPass(1750.0, 0.707, sr)},
          plateAp1{MicroAllpass(int(sr * 0.00037), 0.38), MicroAllpass(int(sr * 0.00043), 0.38)},
          plateAp2{MicroAllpass(int(sr * 0.00089), 0.32), MicroAllpass(int(sr * 0.00097), 0.32)},
          airRoll{ViolinLowPass(11800.0, 0.65, sr), ViolinLowPass(11800.0, 0.65, sr)},
          openDcPole(std::exp(-2.0 * PI * 60.0 / sr)) {
        // Open strings G3, D4, A4, E5: material-tuned damping & exact phase-delay compensation.
        constexpr double openRt60[4] = {2.40, 2.20, 2.00, 1.70};
        constexpr double openDampHz[4] = {3200.0, 3800.0, 4600.0, 5600.0};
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
            contour[ch].emplace_back(880,   -0.85, 0.80, sr); // slight hollow-box cleanup
            contour[ch].emplace_back(1240,   1.10, 0.65, sr); // warm woody nasal formant
            contour[ch].emplace_back(1720,  -0.75, 0.90, sr); // keeps upper mids open, not honky
            contour[ch].emplace_back(2480,   0.95, 0.72, sr); // broad Italian singing polish
            contour[ch].emplace_back(5200,  -1.10, 0.82, sr);
            contour[ch].emplace_back(7200,  -2.60, 0.78, sr);
            contour[ch].emplace_back(10200, -5.20, 0.75, sr);
        }
    }

    void process(std::vector<float>& m) {
        for (size_t i = 0; i < m.size(); ++i) {
            const int c = int(i & 1);
            double x = m[i];

            // DC-blocked input into sympathetic open strings so low energy never accumulates.
            const double symIn = x - openDcX[c] + openDcPole * openDcY[c];
            openDcX[c] = x;
            openDcY[c] = symIn;

            double ring = 0.0;
            for (int j = 0; j < 4; ++j) {
                const double d = open[c][j].read(openLength[j]);
                soft[c][j] += openCoeff[j] * (d - soft[c][j]);
                open[c][j].write(float(0.0032 * symIn + openGain[j] * soft[c][j]));
                ring += d;
            }
            x += ring;

            // Band-limited direct bridge component retains transient definition and phase
            // continuity (~30%), while corpus modes + diffused spruce plate carry the tone.
            double y = 0.30 * directHighCut[c].run(directLowCut[c].run(x));
            for (auto& mode : modes[c]) y += mode.run(x);

            // High-frequency diffuse plate radiation for natural spruce shimmer.
            const double plate = plateAp2[c].run(plateAp1[c].run(plateHp[c].run(x)));
            y += 0.14 * plate;

            for (auto& band : contour[c]) y = band.run(y);
            y = airRoll[c].run(y);
            m[i] = float(BODY_GAIN * y);
        }
    }
};

// Rosin friction curve (Stribeck hyperbola, static 1.2 falling to 0.35), solved against the
// string each substep with stick-slip hysteresis and subtle rosin-grain modulation of sliding friction.
struct Friction {
    bool slipping = false;
    double v0 = 0.18;
    double run(double dv, double force, double grain = 0.0) {
        const double mus = 1.20;
        const double mud = std::clamp(0.35 * (1.0 + 0.55 * grain), 0.18, 0.55);
        const double vEff = std::max(0.02, v0 * (1.0 + 0.18 * grain));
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
    double prevOut = 0.0;
    Friction grip;
    double torsionShare = 0.16;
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

    // A finger drops or lifts: the same vibration carries on at the new string length.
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

        // Frequency-dependent bridge/string loss + subtle bending-stiffness dispersion.
        lp = (1.0 - pole) * gain * in + pole * lp;
        const double dispOut = dispCoeff * lp + dispX1 - dispCoeff * dispY1;
        dispX1 = lp;
        dispY1 = dispOut;

        const double br = -dispOut;
        const double nut = -readCubic(neck, nLen);

        // Torsional waves travel ~5.2x faster and are heavily high-frequency damped.
        const double rawTb = readCubic(twistBridge, std::max(1.5, bLen / 5.2));
        const double rawTn = readCubic(twistNeck, std::max(1.5, nLen / 5.2));
        twLpB += twCoeff * (rawTb - twLpB);
        twLpN += twCoeff * (rawTn - twLpN);
        const double tb = -0.68 * twLpB;
        const double tn = -0.68 * twLpN;

        double add = 0.0, twist = 0.0;
        if (force > 1e-6) {
            add = grip.run(bow - (br + nut + tb + tn), force, grain);
            if (grip.slipping) add *= 1.0 + 0.35 * grain; // subtle velocity-side rosin texture
            twist = torsionShare * add;
            add *= (1.0 - torsionShare);
        } else {
            grip.slipping = false;
        }

        neck.write(float(br + add + hit));
        bridge.write(float(nut + add + hit));
        twistNeck.write(float(tb + twist));
        twistBridge.write(float(tn + twist));

        // Rigid-termination transverse bridge force: Z0 * (v_in - v_out) = 0.5 * (in + lp).
        return 0.5 * (in + lp);
    }
};

// One bowed line: a single note, or a slurred chain that shares bow, vibrato and string.
struct Offline { int push(float, float) { return 0; } double expression() const { return -1; } };
template <class Live = Offline>
void phrase(std::vector<float>& out, int sr, const std::vector<N>& p, int bpm, const float* k,
                   const int* curve, int curveCount, Live* live = nullptr, std::vector<float>* trace = nullptr) {
    auto at = [&](int step) { return size_t((long long)step * sr * 15 / bpm); };
    size_t begin = at(p[0].start), total = at(p.back().start + p.back().len) + sr * 6 / 10, i = 0;

    // 2x oversampling inside the nonlinear bowed-string loop dramatically cleans up aliasing
    // and digital rasp on upper registers and hard attacks (kept safe within the 4096-sample buffer).
    const int os = sr <= 96000 ? 2 : 1;
    const double effSr = double(sr) * os;
    const double twCoeff = 1.0 - std::exp(-2.0 * PI * 2500.0 / effSr);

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

    // Sample-rate-invariant smoothing & noise-coloring filters.
    const double hissCoeff = 1.0 - std::exp(-2.0 * PI * 3200.0 / sr);
    const double driftCoeff = 1.0 - std::exp(-1.0 / (sr * 0.45));
    const double driftSmoothCoeff = 1.0 - std::exp(-1.0 / (sr * 0.12));
    const double bendCoeff = 1.0 - std::exp(-1.0 / (sr * 0.0056));
    const double exprCoeff = 1.0 - std::exp(-1.0 / (sr * 0.011));
    const double levelCoeff = 1.0 - std::exp(-1.0 / (sr * 0.055));
    const double panCoeff = 1.0 - std::exp(-1.0 / (sr * 0.011));
    const double lowCoeff = 1.0 - std::exp(-2.0 * PI * 820.0 / sr);
    const double muteCoeff = 1.0 - std::exp(-2.0 * PI * 2100.0 / sr);
    const double fingerTapCoeff = 1.0 - std::exp(-2.0 * PI * 680.0 / sr);
    ViolinBandPass attackChuff(2200.0, 1.15, sr);
    ViolinBandPass rosinAir(3400.0, 0.95, sr);
    ViolinPeak muteDip(1150.0, -3.5, 1.6, sr);

    // Subtle, deterministic per-note human performance variations.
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
        // Scale integrated white noise up slightly so true wander is a gentle ~1.5% breathing motion.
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

        // Tasteful vibrato coupling: subtle rocking nuance instead of heavy tremolo pumping.
        const double rockSpeed = 1.0 + std::clamp(0.0040 * bend, -0.08, 0.08);
        const double rockPress = 1.0 + std::clamp(0.0018 * bend, -0.04, 0.04);
        double speed = rockSpeed * (0.03 + 0.17 * level) * env * stroke.speed * swell * dip
                     * (1.0 + bowWander) * bowSpeedVariation;
        speed *= bowReversal(n.art, since, noteTechnique);

        // Dynamic bow contact point (beta): players move slightly closer to the bridge when playing
        // forte (singing focus) and toward the fingerboard when playing piano (warm, airy). On very
        // high stopped notes, the shorter string length naturally increases relative beta slightly.
        constexpr int openMidi[4] = {55, 62, 69, 76};
        const double stoppedFrac = std::clamp(double(n.midi - openMidi[stringIndex]) / 24.0, 0.0, 1.0);
        const double dynBetaScale = 1.15 - 0.28 * std::clamp(level, 0.0, 1.1);
        const double stopBetaScale = 1.0 + 0.14 * stoppedFrac * stoppedFrac;
        double beta = (s.beta > 0.0 ? s.beta : (0.10 + 0.15 * k[5] + bowPositionVariation))
                    * stringProfile.bowPosition * dynBetaScale * stopBetaScale
                    * (1.0 + std::clamp(1.8 * bowWander, -0.08, 0.08));
        beta = std::clamp(beta, s.beta > 0.0 ? 0.025 : 0.045, 0.42);

        double force = pluck ? 0.0 : (FORCE_LO + 0.58 * k[4]) * s.press * stringProfile.bowPressure
                       * (0.03 + 0.17 * level) / (0.85 * beta)
                       * env * stroke.force * bowForceVariation * rockPress
                       * std::pow(std::min(1.0, 620.0 / f), HIGH_EASE);

        const double bite = slurred ? 0.35 * std::exp(-since / 0.012)
                                    : (0.55 + s.accent) * std::exp(-age / 0.024);
        const double grit = std::clamp((k[4] - 0.5) * 2.0, 0.0, 1.0);
        const double grain = hiss * (0.005 + 0.18 * grit) * std::min(s.noise, 1.5) * (1.0 + bite);
        force *= 1.0 + 0.48 * grit * grit;
        if (lifted) {
            const double c = std::min(1.0, env / 0.30);
            force *= c * c;
        }
        strings[which].grip.v0 = std::max(0.03, (0.18 * stringProfile.rosin) - 0.14 * grit);

        // Sample-rate-invariant string reflection filter (Hz-parameterized) & pitch-scaled loop gain.
        const double stringRegister = std::clamp((n.midi - 55.0) / 38.0, 0.0, 1.0);
        const double vibDamp = 1.0 - 0.015 * std::clamp(std::fabs(bend) / 30.0, 0.0, 1.0);
        double lpHz = stringProfile.lpHz * (0.86 + 0.30 * k[6]) * (0.90 + 0.24 * level) * vibDamp;
        if (pluck) lpHz *= 1.28; // brighter natural decay when plucked
        if (n.art == PONTICELLO) lpHz *= 1.32;
        lpHz = std::clamp(lpHz, 1800.0, effSr * 0.40);
        const double pole = std::exp(-2.0 * PI * lpHz / effSr);

        // Phase-compensate both the 1-pole loss filter and the 1st-order stiffness allpass.
        const double o = 2.0 * PI * f / effSr;
        const double lpDelay = std::atan2(pole * std::sin(o), 1.0 - pole * std::cos(o)) / o;
        const double dispDelay = String::allpassPhaseDelay(stringProfile.dispersion, o);
        loop = std::max(6.0, effSr / f - lpDelay - dispDelay);

        const double sinceChange = changed ? double(t - changed) / sr : 1.0;
        const double baseGain = std::exp(-stringProfile.decayRate / std::max(120.0, f));
        const double bowGain = sinceChange < 0.007 ? baseGain * 0.96 : baseGain;
        const double loopGain = (pluck || lifted) ? pluckRing(n.art, f, noteTechnique) : bowGain;
        const double hitBase = pluck ? pluckExcitation(n.art, n.vel, since * sr, loop / os, soft, noteTechnique) : 0.0;

        // Soft, woody fingertip thump on clean-slur finger drops instead of a raw white click.
        fingerTap += fingerTapCoeff * ((sinceChange < 0.003 ? white * 0.010 * level : 0.0) - fingerTap);
        // Subtle attack "chuff" excites the string/body during bow grabs and string crossings.
        const double chuffRaw = attackChuff.run(white);
        const double chuff = pluck ? 0.0 : chuffRaw * (0.0020 * bite * std::min(1.5, force * 2.5) * s.noise);
        const double hit = hitBase + fingerTap + chuff;

        if (!havePrev) {
            prevSpeed = speed; prevForce = force; prevLoop = loop; prevBeta = beta;
            havePrev = true;
        }

        // Run the nonlinear waveguide string at 2x oversampling (when sr <= 96 kHz).
        double y = 0.0;
        if (os == 2) {
            const double y0 = strings[which].run(
                0.5 * (prevLoop + loop), 0.5 * (prevBeta + beta), pole, twCoeff, loopGain,
                0.5 * (prevSpeed + speed), 0.5 * (prevForce + force), grain, hit);
            const double y1 = strings[which].run(
                loop, beta, pole, twCoeff, loopGain,
                speed, force, grain, 0.0);
            // Clean 3-tap linear-phase FIR downsample attenuates aliasing near Nyquist.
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

        // Register-dependent string radiation damping: G/D stay warm and rounded, A/E sing clearly.
        double cut = (5400.0 + 1900.0 * stringRegister
                    + 1900.0 * k[6] * (0.25 + 0.75 * level))
                    * stringProfile.spectralCut * s.bright;
        if (pluck) cut *= 1.15;
        cut = std::clamp(cut, 1600.0, std::min(15000.0, sr * 0.44));
        const double c = std::exp(-2.0 * PI * cut / sr);
        tone = (1.0 - c) * y + c * tone;
        low += lowCoeff * (tone - low);
        y = n.art == PONTICELLO ? 1.55 * (tone - 0.68 * low) : tone;

        // Realistic bridge mute (sul sordino): warm darkening + subtle nasal 1.15 kHz attenuation.
        if (n.art == SORDINO) {
            mute1 += muteCoeff * (y - mute1);
            mute2 += muteCoeff * (mute1 - mute2);
            y = 1.42 * muteDip.run(mute2);
        }
        if (n.art == COLLEGNO && since < 0.004)
            y += white * 0.14 * (n.vel / 127.0);

        // Band-limited airy rosin whisper coupled to slipping state, pressure, and bridge proximity.
        if (!pluck) {
            const double slipTexture = strings[which].grip.slipping ? 1.0 : 0.30;
            const double proxGain = std::clamp(0.14 / beta, 0.55, 1.85);
            const double airNoise = rosinAir.run(white);
            y += airNoise * std::sqrt(std::max(0.0, speed * force))
               * (0.0040 + 0.018 * grit * grit) * s.noise * slipTexture * proxGain * textureVariation;
            y += chuff * 0.42;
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