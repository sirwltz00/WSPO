// VIOLIN: its acoustic identity. Per-articulation values, crisp bow/string rosin friction,
// register-accurate string losses & torsional ratios, stiffness dispersion, finger-flesh
// nut damping, 4-string physical legato & crossing engine, dynamic 2x/4x oversampling,
// SWAM-style behavioral expression & interactive bow compensation, register-aware vibrato,
// zero-phasing minimum-phase Cremonese body, and diffused intimate studio ambience.
// Playing techniques live in articulations/bowed_strings.h.
#pragma once
#include "../articulations/bowed_strings.h"
#include <vector>

namespace wspo {
// att, rel, hold, accent, vib, beta, press, bright, noise, ring
const Style STYLE[15] = {
    {.024,.090,1.00,0.16,0.72,0.000,1.00,1.00,0.88,.95},  // SUSTAIN: warm catch, singing body
    {.018,.085,1.00,0.04,0.92,0.000,0.96,0.99,0.68,.95},  // LEGATO: fluid, connected, lyrical
    {.030,.110,1.00,0.14,1.25,0.000,1.00,1.01,0.88,.95},  // VIBRATO: lush singing solo tone
    {.006,.028,0.38,0.48,0.00,0.000,1.12,1.06,1.15,.96},  // STACCATO: crisp stopped bite
    {.003,.020,0.15,0.72,0.00,0.000,0.90,1.12,1.95,.99},  // SPICCATO: elastic off-string bounce
    {.012,.045,0.86,0.28,0.36,0.000,1.02,1.02,1.02,.95},  // DETACHE: clear separate strokes
    {.005,.065,0.78,0.80,0.68,0.000,1.20,1.10,1.50,.95},  // MARCATO: heroic martele bite
    {.001,.020,0.00,0.00,0.00,0.000,1.00,0.86,0.00,.994}, // PIZZICATO: woody plucked ring
    {.065,.130,1.00,0.00,0.78,0.000,0.84,0.40,0.45,.95},  // SORDINO: muted velvety bridge
    {.016,.065,1.00,0.18,0.00,0.000,0.94,0.99,1.70,.95},  // TREMOLO: shimmering light tip
    {.018,.065,1.00,0.00,0.15,0.000,0.98,1.01,0.82,.95},  // TRILL: agile finger clarity
    {.006,.028,0.96,0.06,0.00,0.000,0.98,1.03,0.72,.95},  // RUNS: steady bow, snappy left hand
    {.001,.020,0.00,0.00,0.00,0.000,1.00,1.16,0.00,.96},  // COLLEGNO: wooden battuto click
    {.030,.085,1.00,0.08,0.32,0.046,0.78,1.38,1.70,.95},  // PONTICELLO: glassy close-bridge shimmer
    {.068,.125,1.00,0.00,0.74,0.260,0.66,0.48,0.50,.95}   // TASTO: airy whisper over fingerboard
};

constexpr double BODY_GAIN = 0.50, FORCE_LO = 0.056, HIGH_EASE = 0.62;
constexpr Technique VIOLIN_TECHNIQUE = {0.062, 0.082, 6.8, 7.2, 0.13, 0.06, 0.38, 1.25, 196.0, 3.2};

// Distinct open-string identities calibrated to real violin physics (Fletcher & Rossing):
// wound G/D have much lower torsional ratio & warmer corner rounding; plain steel E has ~7.4
// torsional ratio, higher stiffness dispersion, and a pure silvery singing core.
struct StringProfile {
    double lpHz;          // reflection lowpass corner in Hz (controls harmonic warmth per string)
    double spectralCut;   // radiation-side brightness multiplier
    double bowPressure;   // relative normal bow pressure
    double bowPosition;   // relative bow-to-bridge distance (beta multiplier)
    double torsionShare;  // fraction of friction impulse entering torsional waves
    double torsionRatio;  // c_torsional / c_transverse (wound G ~3.4, plain steel E ~7.4)
    double rosin;         // relative Stribeck knee velocity scale
    double dispersion;    // 1st-order allpass stiffness coefficient (negative = sharp partials)
    double decayRate;     // effective loop-loss rate constant
    double pizzLpHz;      // plucked reflection lowpass corner (warm gut/synthetic decay)
    double openRingDecay; // natural unbowed decay time multiplier
};
constexpr StringProfile VIOLIN_STRINGS[4] = {
    { 4100.0, 0.88, 1.075, 1.038, 0.16, 3.4, 1.08, -0.026, 5.6, 2900.0, 1.28 }, // G: wound, warm dark woody core
    { 5100.0, 0.94, 1.035, 1.018, 0.16, 4.1, 1.03, -0.022, 5.0, 3500.0, 1.24 }, // D: wound, rich tenor glow
    { 6200.0, 1.00, 1.000, 1.000, 0.15, 5.0, 1.00, -0.022, 4.6, 4200.0, 1.20 }, // A: balanced singing voice
    { 7200.0, 1.05, 0.945, 0.985, 0.13, 7.4, 0.94, -0.044, 4.2, 4900.0, 1.15 }  // E: steel, pure silver sheen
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

// Contextual fingering with hysteresis: avoids unnecessary string crossings and open-string
// pops (e.g., D5 -> E5 -> D5 stays smoothly stopped on the A string during a slur).
inline int chooseViolinString(int midi, int prevString, bool slurred) {
    constexpr int open[4] = {55, 62, 69, 76};
    if (prevString >= 0 && prevString < 4) {
        const int prevStop = midi - open[prevString];
        if (slurred && prevStop >= 1 && prevStop <= 14) return prevString;
        if (!slurred && prevStop >= 1 && prevStop <= 10) return prevString;
        if (!slurred && (midi == 55 || midi == 62 || midi == 69 || midi == 76))
            return violinStringIndex(midi);
    }
    if (slurred) {
        for (int i = 3; i >= 0; --i) {
            const int stop = midi - open[i];
            if (stop >= 1 && stop <= 12) return i;
        }
    }
    return violinStringIndex(midi);
}

inline std::vector<float> autoBend(int midi, int start, int len, int art, int bpm, float depth, float rate) {
    return autoBend(STYLE, midi, start, len, art, bpm, depth, rate);
}

// 4-point cubic Lagrange fractional delay read (strictly passive across fractional offset).
inline double readDelayCubic(const Delay& d, double delay) {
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

// Exact-peak-gain 2-pole RBJ bandpass resonator (used strictly for low-frequency A0/B1 bloom
// at 0-degree resonance phase — never for high-frequency alternating-polarity phasing!).
struct ViolinMode {
    double b0 = 0.0, a1 = 0.0, a2 = 0.0;
    double x1 = 0.0, x2 = 0.0, y1 = 0.0, y2 = 0.0;
    ViolinMode(double f, double q, double gain, double sr) {
        f = std::clamp(f, 20.0, sr * 0.44);
        q = std::max(0.5, q);
        const double w = 2.0 * PI * f / sr;
        const double alpha = std::sin(w) / (2.0 * q);
        const double a0 = 1.0 + alpha;
        b0 = (gain * alpha) / a0;
        a1 = (-2.0 * std::cos(w)) / a0;
        a2 = (1.0 - alpha) / a0;
    }
    inline double run(double x) {
        const double y = b0 * (x - x2) - a1 * y1 - a2 * y2;
        x2 = x1; x1 = x; y2 = y1; y1 = y;
        return y;
    }
};

struct ViolinPeak {
    double b0, b1, b2, a1, a2;
    double x1 = 0, x2 = 0, y1 = 0, y2 = 0;
    ViolinPeak(double f, double db, double q, double sr) {
        f = std::clamp(f, 20.0, sr * 0.45);
        const double A = std::pow(10.0, db / 40.0);
        const double w = 2.0 * PI * f / sr;
        const double alpha = std::sin(w) / (2.0 * q);
        const double a0 = 1.0 + alpha / A;
        b0 = (1.0 + alpha * A) / a0;
        b1 = (-2.0 * std::cos(w)) / a0;
        b2 = (1.0 - alpha * A) / a0;
        a1 = (-2.0 * std::cos(w)) / a0;
        a2 = (1.0 - alpha / A) / a0;
    }
    inline double run(double x) {
        const double y = b0 * x + b1 * x1 + b2 * x2 - a1 * y1 - a2 * y2;
        x2 = x1; x1 = x; y2 = y1; y1 = y;
        return y;
    }
};

struct ViolinLowPass {
    double b0, b1, b2, a1, a2;
    double x1 = 0, x2 = 0, y1 = 0, y2 = 0;
    ViolinLowPass(double f, double q, double sr) {
        f = std::clamp(f, 20.0, sr * 0.45);
        const double w = 2.0 * PI * f / sr;
        const double c = std::cos(w), alpha = std::sin(w) / (2.0 * q);
        const double a0 = 1.0 + alpha;
        b0 = (0.5 * (1.0 - c)) / a0;
        b1 = (1.0 - c) / a0;
        b2 = b0;
        a1 = (-2.0 * c) / a0;
        a2 = (1.0 - alpha) / a0;
    }
    inline double run(double x) {
        const double y = b0 * x + b1 * x1 + b2 * x2 - a1 * y1 - a2 * y2;
        x2 = x1; x1 = x; y2 = y1; y1 = y;
        return y;
    }
};

struct ViolinHighPass {
    double b0, b1, b2, a1, a2;
    double x1 = 0, x2 = 0, y1 = 0, y2 = 0;
    ViolinHighPass(double f, double q, double sr) {
        f = std::clamp(f, 20.0, sr * 0.45);
        const double w = 2.0 * PI * f / sr;
        const double c = std::cos(w), alpha = std::sin(w) / (2.0 * q);
        const double a0 = 1.0 + alpha;
        b0 = (0.5 * (1.0 + c)) / a0;
        b1 = (-(1.0 + c)) / a0;
        b2 = b0;
        a1 = (-2.0 * c) / a0;
        a2 = (1.0 - alpha) / a0;
    }
    inline double run(double x) {
        const double y = b0 * x + b1 * x1 + b2 * x2 - a1 * y1 - a2 * y2;
        x2 = x1; x1 = x; y2 = y1; y1 = y;
        return y;
    }
};

struct ViolinBandPass {
    double b0, b1, b2, a1, a2;
    double x1 = 0, x2 = 0, y1 = 0, y2 = 0;
    ViolinBandPass(double f, double q, double sr) {
        f = std::clamp(f, 20.0, sr * 0.45);
        const double w = 2.0 * PI * f / sr;
        const double c = std::cos(w), alpha = std::sin(w) / (2.0 * q);
        const double a0 = 1.0 + alpha;
        b0 = alpha / a0;
        b1 = 0.0;
        b2 = -alpha / a0;
        a1 = (-2.0 * c) / a0;
        a2 = (1.0 - alpha) / a0;
    }
    inline double run(double x) {
        const double y = b0 * x + b1 * x1 + b2 * x2 - a1 * y1 - a2 * y2;
        x2 = x1; x1 = x; y2 = y1; y1 = y;
        return y;
    }
};

// Allpass diffuser (unity magnitude everywhere — adds intimate studio air with zero comb phasing).
struct ViolinAllPass {
    std::vector<float> buf;
    size_t pos = 0;
    double g = 0.5;
    ViolinAllPass(double ms, double gain, int sr)
        : buf(std::max<size_t>(4, size_t(sr * ms * 0.001)), 0.0f), g(gain) {}
    inline double run(double x) {
        const double d = buf[pos];
        const double y = -g * x + d;
        buf[pos] = float(x + g * y);
        if (++pos >= buf.size()) pos = 0;
        return y;
    }
};

// Kept for external API compatibility (matches signature modes & Bridge Hill).
inline std::vector<Mode> bodyModes(int, double r) {
    std::vector<Mode> modes;
    auto add = [&](double f, double q, double gain) {
        if (f >= r * 0.44) return;
        modes.emplace_back(f, q, gain, r);
    };
    add(276,  7.5, 0.24); // A0
    add(468,  8.5, 0.18); // B1-
    add(546,  8.0, 0.24); // B1+
    add(2520, 1.3, 0.55); // Bridge Hill
    return modes;
}

// Zero-phasing Cremonese violin body radiation model:
// - Cascaded minimum-phase transfer function models A0/B1-/B1+, deep Cremonese valleys
//   (368 Hz, 675 Hz), anti-nasal 1.09 kHz dip, broad singing Bridge Hill (2.52 kHz),
//   and smooth upper-plate rolloff (zero parallel alternating-polarity flanging!).
// - Tiny strictly same-polarity low-frequency A0/B1-/B1+ modal bloom adds authentic
//   woody decay ring to attacks/pizz/spiccato with zero HF phase cancellation.
// - Subtle diffused stereo ambience (allpass-diffused >= 13.7 ms, -26 dB) with
//   frequency-independent stereo balance (100% mono-compatible, zero comb phasing!).
struct Body {
    Delay open[2][4];
    double soft[2][4] = {}, openLength[4], openGain[4], openInGain[4], openCoeff[4];
    double openDcX[2] = {}, openDcY[2] = {};
    std::vector<ViolinPeak> contour[2];
    std::vector<ViolinMode> lowBloom[2];
    ViolinHighPass bodySubCut[2];
    ViolinLowPass bodyAirLp[2];
    ViolinAllPass diff1, diff2;
    ViolinLowPass earlyLp;
    std::vector<float> earlyBuf;
    size_t earlyLen = 0, earlyPos = 0, earlyTapL = 1, earlyTapR = 1;
    double openDcPole;

    explicit Body(int sr)
        : bodySubCut{ViolinHighPass(195.0, 0.72, sr), ViolinHighPass(195.0, 0.72, sr)},
          bodyAirLp{ViolinLowPass(10500.0, 0.707, sr), ViolinLowPass(10500.0, 0.707, sr)},
          diff1(3.7, 0.52, sr),
          diff2(5.9, 0.48, sr),
          earlyLp(4200.0, 0.707, sr),
          openDcPole(std::exp(-2.0 * PI * 65.0 / sr)) {
        // Gentle, Q-normalized sympathetic open strings (-25.2 dB whisper — never phases vibrato!).
        constexpr double openRt60[4] = {1.90, 1.75, 1.55, 1.35};
        constexpr double openDampHz[4] = {2600.0, 3100.0, 3700.0, 4400.0};
        constexpr double targetSymPeak = 0.055;
        for (int i = 0; i < 4; ++i) {
            const double fi = midiHz(55 + 7 * i);
            const double a = 1.0 - std::exp(-2.0 * PI * openDampHz[i] / sr);
            const double p = 1.0 - a;
            const double w = 2.0 * PI * fi / sr;
            const double lpPhase = std::atan2(p * std::sin(w), 1.0 - p * std::cos(w)) / w;
            openCoeff[i] = a;
            openLength[i] = std::max(2.0, sr / fi - lpPhase);
            openGain[i] = std::pow(10.0, -3.0 / (openRt60[i] * fi));
            openInGain[i] = targetSymPeak * (1.0 - openGain[i]);
        }

        // Identical minimum-phase spectral shape on L and R (zero inter-channel phase drift!).
        for (int ch = 0; ch < 2; ++ch) {
            contour[ch].emplace_back(276.0,   6.0, 5.0,  sr); // A0: cavity air warmth
            contour[ch].emplace_back(368.0,  -8.5, 2.4,  sr); // deep A0/B1- valley (no boxiness)
            contour[ch].emplace_back(468.0,   4.6, 5.8,  sr); // B1-: lower corpus resonance
            contour[ch].emplace_back(505.0,  -2.6, 7.2,  sr); // doublet dip between B1- & B1+
            contour[ch].emplace_back(546.0,   6.0, 5.4,  sr); // B1+: singing upper corpus peak
            contour[ch].emplace_back(675.0,  -5.5, 2.8,  sr); // transition valley
            contour[ch].emplace_back(880.0,   1.8, 3.6,  sr); // warm woody throat
            contour[ch].emplace_back(1090.0, -2.5, 2.5,  sr); // restrained 1 kHz (anti-nasality)
            contour[ch].emplace_back(1420.0,  2.2, 2.9,  sr); // vocal wood clarity
            contour[ch].emplace_back(1880.0, -1.6, 2.6,  sr); // silky transition into bridge hill
            contour[ch].emplace_back(2520.0,  5.8, 1.25, sr); // broad singing Bridge Hill
            contour[ch].emplace_back(3480.0,  2.2, 2.0,  sr); // bridge rocking brilliance
            contour[ch].emplace_back(5200.0, -1.8, 1.2,  sr); // gentle silk (never harsh/metallic)

            // Same-polarity low-body decay bloom (<= 550 Hz only -> zero HF phasing!).
            lowBloom[ch].emplace_back(276.0, 7.5, 0.24, double(sr));
            lowBloom[ch].emplace_back(468.0, 8.5, 0.18, double(sr));
            lowBloom[ch].emplace_back(546.0, 8.0, 0.24, double(sr));
        }

        // Diffused intimate wood-studio ambience starting at 13.7 ms / 17.3 ms (no 4 ms comb!).
        earlyLen = size_t(sr * 0.028) + 8;
        earlyBuf.assign(earlyLen, 0.0f);
        earlyTapL = std::min(earlyLen - 1, std::max<size_t>(1, size_t(sr * 0.0137)));
        earlyTapR = std::min(earlyLen - 1, std::max<size_t>(1, size_t(sr * 0.0173)));
    }

    void process(std::vector<float>& m) {
        const size_t frames = m.size() / 2;
        for (size_t f = 0; f < frames; ++f) {
            const double inL = m[2 * f];
            const double inR = m[2 * f + 1];
            const double symMix = 0.25 * (inL + inR);
            double out[2] = {0.0, 0.0};

            for (int c = 0; c < 2; ++c) {
                double x = c == 0 ? inL : inR;

                // Subtle open-string sympathetic glow.
                const double symRaw = 0.65 * x + symMix;
                const double symIn = symRaw - openDcX[c] + openDcPole * openDcY[c];
                openDcX[c] = symRaw;
                openDcY[c] = symIn;
                double ring = 0.0;
                for (int j = 0; j < 4; ++j) {
                    const double d = readDelayCubic(open[c][j], openLength[j]);
                    soft[c][j] += openCoeff[j] * (d - soft[c][j]);
                    open[c][j].write(float(openInGain[j] * symIn + openGain[j] * soft[c][j]));
                    ring += d;
                }
                x += ring;

                // Pure minimum-phase Cremonese body shaping + low-end resonant wood bloom.
                double y = bodySubCut[c].run(x);
                for (auto& band : contour[c]) y = band.run(y);
                double bloom = 0.0;
                for (auto& mode : lowBloom[c]) bloom += mode.run(x);
                out[c] = bodyAirLp[c].run(y + bloom);
            }

            // Diffused intimate stereo halo (-26 dB, mono-compatible, zero comb filtering).
            const double mono = 0.5 * (out[0] + out[1]);
            const double diffused = earlyLp.run(diff2.run(diff1.run(mono)));
            earlyBuf[earlyPos] = float(diffused);
            const double erL = earlyBuf[(earlyPos + earlyLen - earlyTapL) % earlyLen];
            const double erR = earlyBuf[(earlyPos + earlyLen - earlyTapR) % earlyLen];
            if (++earlyPos >= earlyLen) earlyPos = 0;

            double oL = BODY_GAIN * (out[0] + 0.052 * erL);
            double oR = BODY_GAIN * (out[1] - 0.052 * erR);

            // Gentle wood headroom knee only on extreme ff peaks.
            if (std::fabs(oL) > 0.92) oL = std::copysign(0.92 + 0.16 * std::tanh((std::fabs(oL) - 0.92) / 0.16), oL);
            if (std::fabs(oR) > 0.92) oR = std::copysign(0.92 + 0.16 * std::tanh((std::fabs(oR) - 0.92) / 0.16), oR);
            m[2 * f]     = float(oL);
            m[2 * f + 1] = float(oR);
        }
    }
};

// Crisp Stribeck rosin friction curve (Friedlander/MSW hyperbolic reflection function).
struct Friction {
    bool slipping = false;
    double v0 = 0.095;
    double run(double dv, double force, double grain = 0.0) {
        const double mus = 1.22;
        const double mud = std::clamp(0.29 * (1.0 + 0.45 * grain), 0.17, 0.46);
        const double vEff = std::max(0.024, v0 * (1.0 + 0.18 * grain));
        const double s = std::fabs(dv);
        if (!slipping && s <= force * mus) return dv;
        const double c = s - force * mud;
        const double disc = (vEff - c) * (vEff - c) - 4.0 * vEff * (force * mus - s);
        if (disc >= 0.0) {
            const double u = (c - vEff + std::sqrt(disc)) * 0.5;
            if (u > 0.0) {
                slipping = true;
                return std::copysign(s - u, dv);
            }
        }
        slipping = false;
        return dv;
    }
};

// Single physical bowed/plucked string waveguide with bridge LP, stiffness allpass,
// nut/stopping-finger flesh-damping LP, string-specific torsional speed ratio,
// and exact zero-DC periodic triangular pluck initializer.
struct String {
    Delay neck, bridge, twistNeck, twistBridge;
    double lp = 0.0, nutLp = 0.0;
    double twLpB = 0.0, twLpN = 0.0;
    double dispX1 = 0.0, dispY1 = 0.0;
    Friction grip;
    double torsionShare = 0.16;
    double torsionRatio = 5.0;
    double dispCoeff = -0.022;

    void reset() {
        for (int i = 0; i < 4096; ++i) {
            neck.b[i] = 0.0f;
            bridge.b[i] = 0.0f;
            twistNeck.b[i] = 0.0f;
            twistBridge.b[i] = 0.0f;
        }
        neck.w = bridge.w = twistNeck.w = twistBridge.w = 0;
        lp = nutLp = twLpB = twLpN = dispX1 = dispY1 = 0.0;
        grip.slipping = false;
    }

    static double allpassPhaseDelay(double a, double w) {
        if (w < 1e-6) return (1.0 - a) / (1.0 + a);
        return 1.0 - (2.0 / w) * std::atan2(a * std::sin(w), 1.0 + a * std::cos(w));
    }

    static double smoothedStep(double x) {
        x = std::clamp(x, 0.0, 1.0);
        return x * x * (3.0 - 2.0 * x);
    }

    static double pluckWaveAt(double u, double p, double w) {
        u -= std::floor(u);
        const double hw = 0.5 * w;
        double s = 0.0;
        if (u < hw) s = smoothedStep((u + hw) / w);
        else if (u < p - hw) s = 1.0;
        else if (u < p + hw) s = 1.0 - smoothedStep((u - (p - hw)) / w);
        else if (u < 1.0 - hw) s = 0.0;
        else s = smoothedStep((u - (1.0 - hw)) / w);
        return s - p;
    }

    void initPluck(double loop, double beta, double amp, double fingerWidthSamples) {
        reset();
        const double p = std::clamp(beta, 0.04, 0.45);
        const double bLen = std::max(1.5, loop * p);
        const double nLen = std::max(1.5, loop * (1.0 - p));
        const double wNorm = std::clamp(fingerWidthSamples / std::max(4.0, loop),
                                        0.012, std::min(0.45 * p, 0.45 * (1.0 - p)));
        const int maxB = std::min(4000, int(std::ceil(bLen)) + 6);
        const int maxN = std::min(4000, int(std::ceil(nLen)) + 6);
        for (int i = 1; i <= maxB; ++i) {
            const double pos = bLen - double(i);
            bridge.b[(bridge.w - i) & 4095] = float(amp * pluckWaveAt(pos / loop, p, wNorm));
        }
        for (int i = 1; i <= maxN; ++i) {
            const double pos = bLen + (nLen - double(i));
            neck.b[(neck.w - i) & 4095] = float(-amp * pluckWaveAt(pos / loop, p, wNorm));
        }
        lp = dispX1 = dispY1 = amp * pluckWaveAt(0.0, p, wNorm);
        nutLp = -amp * pluckWaveAt(p, p, wNorm);
    }

    double run(double loop, double beta, double brPole, double nutPole, double twCoeff,
               double brGain, double nutGain, double bow, double force, double grain, double hit) {
        const double bLen = std::max(1.5, loop * beta);
        const double nLen = std::max(1.5, loop * (1.0 - beta));
        const double in = readDelayCubic(bridge, bLen);

        // Bridge reflection: loss, HF damping, and stiffness dispersion.
        lp = (1.0 - brPole) * brGain * in + brPole * lp;
        const double dispOut = dispCoeff * lp + dispX1 - dispCoeff * dispY1;
        dispX1 = lp;
        dispY1 = dispOut;
        const double br = -dispOut;

        // Nut / stopping-finger reflection: bright open string vs flesh-damped finger.
        const double rawNut = readDelayCubic(neck, nLen);
        nutLp = (1.0 - nutPole) * nutGain * rawNut + nutPole * nutLp;
        const double nut = -nutLp;

        // String-accurate damped torsional waves (faded smoothly if delay nears clamp floor).
        const double tr = std::max(2.0, torsionRatio);
        const double tbLen = bLen / tr;
        const double tnLen = nLen / tr;
        const double activeTorsion = tbLen < 2.2
            ? torsionShare * std::clamp((tbLen - 1.5) / 0.7, 0.0, 1.0)
            : torsionShare;
        double tb = 0.0, tn = 0.0;
        if (activeTorsion > 1e-4 || std::fabs(twLpB) > 1e-6 || std::fabs(twLpN) > 1e-6) {
            const double rawTb = readDelayCubic(twistBridge, std::max(1.5, tbLen));
            const double rawTn = readDelayCubic(twistNeck, std::max(1.5, tnLen));
            twLpB += twCoeff * (rawTb - twLpB);
            twLpN += twCoeff * (rawTn - twLpN);
            tb = -0.58 * twLpB;
            tn = -0.58 * twLpN;
        }

        double add = 0.0, twist = 0.0;
        if (force > 1e-6) {
            add = grip.run(bow - (br + nut + tb + tn), force, grain);
            twist = activeTorsion * add;
            add *= (1.0 - activeTorsion);
        } else {
            grip.slipping = false;
        }

        neck.write(float(br + add + hit));
        bridge.write(float(nut + add + hit));
        twistNeck.write(float(tb + twist));
        twistBridge.write(float(tn + twist));

        // Transverse force incident on the bridge foot.
        return 0.86 * in + 0.14 * lp;
    }
};

// One bowed/plucked phrase: single note or slurred chain across 4 physical strings (G, D, A, E).
struct Offline { int push(float, float) { return 0; } double expression() const { return -1; } };
template <class Live = Offline>
void phrase(std::vector<float>& out, int sr, const std::vector<N>& p, int bpm, const float* k,
            const int* curve, int curveCount, Live* live = nullptr, std::vector<float>* trace = nullptr) {
    auto at = [&](int step) { return size_t((long long)step * sr * 15 / bpm); };
    const size_t begin = at(p[0].start);
    const size_t phraseEnd = at(p.back().start + p.back().len);
    size_t total = phraseEnd + size_t(sr) * 7 / 10;
    size_t i = 0;

    // Dynamic 4x oversampling for high-register phrases (eliminates E6/A6/C7 grain & aliasing!).
    int maxMidi = p[0].midi;
    for (const auto& note : p) maxMidi = std::max(maxMidi, note.midi);
    const int os = (sr <= 48000 && maxMidi >= 78) ? 4 : (sr <= 96000 ? 2 : 1);
    const double effSr = double(sr) * os;
    const double twCoeff = 1.0 - std::exp(-2.0 * PI * 2600.0 / effSr);
    ViolinLowPass aa1(0.39 * sr, 0.541196, effSr);
    ViolinLowPass aa2(0.39 * sr, 1.306563, effSr);
    ViolinLowPass ringAa[4] = {
        ViolinLowPass(0.39 * sr, 0.7071, effSr), ViolinLowPass(0.39 * sr, 0.7071, effSr),
        ViolinLowPass(0.39 * sr, 0.7071, effSr), ViolinLowPass(0.39 * sr, 0.7071, effSr)
    };

    // 4 physical strings (G, D, A, E) on the heap (keeps audio-thread stack minimal).
    std::vector<String> strings(4);
    bool strRinging[4] = {};
    double strLoop[4] = {}, strBeta[4] = {}, strBrPole[4] = {}, strNutPole[4] = {};
    double strBrGain[4] = {}, strNutGain[4] = {}, strRingGain[4] = {};
    double strBowWeight[4] = {}, strLastSpeed[4] = {}, strLastForce[4] = {};
    double strEnergy[4] = {}, strRingAge[4] = {}, strCrossRelStep[4] = {};

    constexpr int openMidi[4] = {55, 62, 69, 76};
    int activeStr = chooseViolinString(p[0].midi, -1, p.size() > 1);
    strBowWeight[activeStr] = 1.0;

    Noise noise{uint32_t(p[0].midi * 7919 + p[0].start * 31 + 1)};
    double pitch = p[0].midi, pitchFrom = pitch, pitchTo = pitch;
    size_t pitchTransitionStart = begin;
    double pitchTransitionFrames = 0.0;
    bool slidingPortamento = false, ascendingTransition = false;

    double level = -1.0, tone = 0.0, low = 0.0, hiss = 0.0;
    double drift = 0.0, driftSmooth = 0.0;
    double pan = p[0].pan;
    double fingerDipEnv = 0.0, fingerTap = 0.0, fingerTapBurst = 0.0;
    double crossCatchEnv = 0.0, crossCatchStrength = 0.0, crossAttStep = 1.0;

    // SWAM-style behavioral phrasing state: melodic gravity & note-internal emotional arc.
    double melodicLean = 1.0, tgtMelodicLean = 1.0;

    // Continuous phrase-level bow direction & stroke tracking.
    double bowStrokeAge = 0.0;
    double currentBowLen = VIOLIN_TECHNIQUE.bowSeconds * (0.90 + 0.22 * 0.5 * (noise() + 1.0));
    double bowDir = 1.0;
    bool reversing = false;
    double revPhase = 0.0, revDur = 0.048;
    int bowReversalCount = 0;

    // Continuous phrase-level organic vibrato & micro-intonation state.
    double vibPhase = 0.0, vibEnv = 0.0;
    double vibRateDrift = 0.0, vibRateWalk = 0.0;
    double vibAmpDrift = 0.0, vibAmpWalk = 0.0;
    double pitchDrift = 0.0, pitchDriftWalk = 0.0;
    const bool startOpen = (p[0].midi == 55 || p[0].midi == 62 || p[0].midi == 69 || p[0].midi == 76);
    double attackIntonation = startOpen ? 0.0 : (-3.0 + 2.2 * noise());
    double bend = 0.0, cents = 0.0;

    // Continuous trill & tremolo state.
    double trillPhase = 0.0, trillJitter = 1.0;
    int trillStep = 0;
    double tremPhase = 0.0, tremJitter = 1.0;

    // Smoothly slewed per-note & per-string parameters (zero click discontinuities across slurs).
    Style curStyle = STYLE[p[0].art];
    const StringProfile* initProf = &VIOLIN_STRINGS[activeStr];
    double curLpHz = initProf->lpHz;
    double curSpecCut = initProf->spectralCut;
    double curStrPress = initProf->bowPressure;
    double curStrBeta = initProf->bowPosition;
    double curTorsion = initProf->torsionShare;
    double curTwRatio = initProf->torsionRatio;
    double curRosin = initProf->rosin;
    double curDisp = initProf->dispersion;
    double curDecayRate = initProf->decayRate;
    double curSpeedVar = 1.0, curForceVar = 1.0, curBetaVar = 0.0, curTexVar = 1.0, curContactVar = 1.0;
    double tgtSpeedVar = 1.0, tgtForceVar = 1.0, tgtBetaVar = 0.0, tgtTexVar = 1.0, tgtContactVar = 1.0;
    double muteMix = p[0].art == SORDINO ? 1.0 : 0.0;
    double pontMix = p[0].art == PONTICELLO ? 1.0 : 0.0;
    bool slewInit = false;

    double prevSpeed = 0.0, prevForce = 0.0, prevLoop = 0.0, prevBeta = 0.12;
    bool havePrev = false, pluckedInit = false;
    double colBounceTime = 0.013;

    // Sample-rate independent smoothing coefficients.
    const double hissCoeff = 1.0 - std::exp(-2.0 * PI * 4000.0 / sr);
    const double driftCoeff = 1.0 - std::exp(-1.0 / (sr * 0.42));
    const double driftSmoothCoeff = 1.0 - std::exp(-1.0 / (sr * 0.11));
    const double slowWalkCoeff = 1.0 - std::exp(-1.0 / (sr * 0.55));
    const double walkSmoothCoeff = 1.0 - std::exp(-1.0 / (sr * 0.15));
    const double leanCoeff = 1.0 - std::exp(-1.0 / (sr * 0.095));
    const double bendCoeff = 1.0 - std::exp(-1.0 / (sr * 0.0055));
    const double exprCoeff = 1.0 - std::exp(-1.0 / (sr * 0.011));
    const double levelCoeff = 1.0 - std::exp(-1.0 / (sr * 0.042));
    const double panCoeff = 1.0 - std::exp(-1.0 / (sr * 0.011));
    const double lowCoeff = 1.0 - std::exp(-2.0 * PI * 850.0 / sr);
    const double paramSlew = 1.0 - std::exp(-1.0 / (sr * 0.016));
    const double mixSlew = 1.0 - std::exp(-1.0 / (sr * 0.018));
    const double fingerTapCoeff = 1.0 - std::exp(-2.0 * PI * 460.0 / sr);
    const double fingerDipDecay = std::exp(-1.0 / (sr * 0.012));
    const double crossCatchDecay = std::exp(-1.0 / (sr * 0.017));
    const double energyDecay = std::exp(-1.0 / (sr * 0.020));

    // Auxiliary acoustic coloring filters.
    ViolinBandPass attackChuff(2900.0, 1.15, sr);
    ViolinBandPass rosinAir(4400.0, 0.90, sr);
    ViolinBandPass fingerWood(580.0, 1.8, sr);
    ViolinBandPass colWoodBp(2350.0, 2.5, sr);
    ViolinLowPass muteLp(1780.0, 0.72, sr);
    ViolinPeak muteBridgeNotch(2550.0, -10.5, 0.85, sr);
    ViolinPeak muteCore(680.0, 2.2, 1.10, sr);

    auto varyGesture = [&](const N& note) {
        const uint32_t seed = uint32_t(note.midi + 1) * 73856093u
                            ^ uint32_t(note.start + 1) * 19349663u
                            ^ uint32_t(note.track + 1) * 83492791u;
        Noise variation{seed};
        auto unit = [&]() { return 0.5 * (variation() + 1.0); };
        tgtSpeedVar = 0.92 + 0.16 * unit();
        tgtForceVar = 0.95 + 0.10 * unit();
        tgtBetaVar = (unit() - 0.5) * 0.008;
        tgtTexVar = 0.94 + 0.12 * unit();
        tgtContactVar = 0.90 + 0.20 * unit();
        if (!slewInit) {
            curSpeedVar = tgtSpeedVar; curForceVar = tgtForceVar;
            curBetaVar = tgtBetaVar; curTexVar = tgtTexVar; curContactVar = tgtContactVar;
            slewInit = true;
        }
    };
    varyGesture(p[0]);
    colBounceTime = 0.011 + 0.005 * (curContactVar - 0.90) / 0.20;

    std::vector<std::vector<float>> curves;
    curves.reserve(p.size());
    for (const auto& n : p) {
        if (n.points) curves.emplace_back(n.bend, n.bend + 2 * n.points);
        else curves.emplace_back();
    }

    long long releaseAt = -1;
    std::vector<std::pair<size_t, int>> expr;
    for (int c = 0; c + 2 < curveCount; c += 3)
        if (curve[c] == p[0].track) expr.push_back({at(curve[c + 1]), curve[c + 2]});
    size_t e = 0;
    double express = expr.empty() ? 1.0 : expr[0].second / 96.0;

    for (size_t t = begin; t < total && (live || trace || 2 * t + 1 < out.size()); ++t) {
        while (i + 1 < p.size() && t >= at(p[i + 1].start)) {
            ++i;
            const int prevStr = activeStr;
            const int nextStr = chooseViolinString(p[i].midi, prevStr, true);
            const bool crossed = (nextStr != prevStr);
            const int signedJump = p[i].midi - p[i - 1].midi;
            const int jump = std::abs(signedJump);
            Noise vary{uint32_t(p[i].midi + 3) * 2654435761u ^ uint32_t(p[i].start + 7) * 2246822519u};
            const double vRand = 1.0 + 0.10 * vary();

            // Musical melodic gravity: ascending phrases bloom slightly, descending relax.
            if (signedJump > 0)
                tgtMelodicLean = std::clamp(1.0 + 0.028 * std::min(jump, 7), 1.0, 1.20);
            else if (signedJump < 0)
                tgtMelodicLean = std::clamp(1.0 - 0.022 * std::min(jump, 6), 0.87, 1.0);
            else
                tgtMelodicLean = 1.0;

            pitchFrom = pitch;
            pitchTo = p[i].midi;
            pitchTransitionStart = t;
            ascendingTransition = (pitchTo > pitchFrom);

            if (crossed) {
                // SWAM-style Mono CrossString Muting: crisp release off old string (no bichord mud!).
                strRinging[prevStr] = true;
                strRingAge[prevStr] = 0.0;
                const int strGap = std::abs(nextStr - prevStr);
                const bool fastRuns = (p[i].art == RUNS);
                const double relSec = fastRuns ? 0.006 : (0.008 + 0.0025 * strGap);
                const double attSec = fastRuns ? 0.007 : (0.011 + 0.0040 * strGap);
                strCrossRelStep[prevStr] = 1.0 / std::max(1.0, sr * relSec);
                crossAttStep = 1.0 / std::max(1.0, sr * attSec);

                activeStr = nextStr;
                if (!strRinging[activeStr]) {
                    strings[activeStr].reset();
                    ringAa[activeStr].x1 = ringAa[activeStr].x2 = 0.0;
                    ringAa[activeStr].y1 = ringAa[activeStr].y2 = 0.0;
                    strBowWeight[activeStr] = 0.0;
                    strEnergy[activeStr] = 0.0;
                }
                strRinging[activeStr] = false;
                pitch = pitchTo;
                pitchTransitionFrames = 0.0;
                slidingPortamento = false;
                crossCatchEnv = 1.0;
                crossCatchStrength = fastRuns ? 0.45 : (0.72 + 0.22 * std::min(2, strGap));
                havePrev = false;
            } else if (cleanSlur(k[7])) {
                pitchTransitionFrames = fingerTransitionTime(
                    jump, ascendingTransition, p[i].art == RUNS, vRand) * sr;
                slidingPortamento = false;
                fingerDipEnv = std::clamp(0.55 + 0.08 * std::min(jump, 7), 0.55, 1.0);
                if (ascendingTransition) fingerTapBurst = 1.0;
            } else {
                pitchTransitionFrames = legatoTransitionTime(jump, k[7], vRand) * sr;
                slidingPortamento = true;
                fingerDipEnv = 0.55;
            }

            if (!reversing && p[i].art != RUNS && p[i].art != TREMOLO
                && bowStrokeAge >= 0.85 * currentBowLen) {
                reversing = true;
                revPhase = 0.0;
                revDur = 0.044;
            }
            if (p[i].art == TRILL && p[i - 1].art != TRILL) {
                trillPhase = 0.0;
                trillStep = 0;
            }
            varyGesture(p[i]);
        }

        const N& n = p[i];
        const StringProfile& prof = VIOLIN_STRINGS[activeStr];
        const Style& tgtStyle = STYLE[n.art];
        const bool pluck = isPlucked(n.art);
        const bool last = (i + 1 == p.size());
        const bool slurred = (i > 0);
        const double since = double(t - at(n.start)) / sr;
        const double age = double(t - begin) / sr;
        const double dur = double(at(n.start + n.len) - at(n.start)) / sr;
        const double uNote = dur > 0.01 ? std::clamp(since / dur, 0.0, 1.0) : 0.0;

        // Slew parameters seamlessly across slurs.
        curStyle.att    += (tgtStyle.att - curStyle.att) * paramSlew;
        curStyle.rel    += (tgtStyle.rel - curStyle.rel) * paramSlew;
        curStyle.hold   += (tgtStyle.hold - curStyle.hold) * paramSlew;
        curStyle.accent += (tgtStyle.accent - curStyle.accent) * paramSlew;
        curStyle.vib    += (tgtStyle.vib - curStyle.vib) * paramSlew;
        curStyle.press  += (tgtStyle.press - curStyle.press) * paramSlew;
        curStyle.bright += (tgtStyle.bright - curStyle.bright) * paramSlew;
        curStyle.noise  += (tgtStyle.noise - curStyle.noise) * paramSlew;
        curLpHz      += (prof.lpHz - curLpHz) * paramSlew;
        curSpecCut   += (prof.spectralCut - curSpecCut) * paramSlew;
        curStrPress  += (prof.bowPressure - curStrPress) * paramSlew;
        curStrBeta   += (prof.bowPosition - curStrBeta) * paramSlew;
        curTorsion   += (prof.torsionShare - curTorsion) * paramSlew;
        curTwRatio   += (prof.torsionRatio - curTwRatio) * paramSlew;
        curRosin     += (prof.rosin - curRosin) * paramSlew;
        curDisp      += (prof.dispersion - curDisp) * paramSlew;
        curDecayRate += (prof.decayRate - curDecayRate) * paramSlew;
        curSpeedVar  += (tgtSpeedVar - curSpeedVar) * paramSlew;
        curForceVar  += (tgtForceVar - curForceVar) * paramSlew;
        curBetaVar   += (tgtBetaVar - curBetaVar) * paramSlew;
        curTexVar    += (tgtTexVar - curTexVar) * paramSlew;
        curContactVar += (tgtContactVar - curContactVar) * paramSlew;
        melodicLean  += (tgtMelodicLean - melodicLean) * leanCoeff;
        muteMix += ((n.art == SORDINO ? 1.0 : 0.0) - muteMix) * mixSlew;
        pontMix += ((n.art == PONTICELLO ? 1.0 : 0.0) - pontMix) * mixSlew;

        const int stoppedSemis = std::max(0, n.midi - openMidi[activeStr]);
        const bool isOpenString = (stoppedSemis == 0);
        const double stoppedFrac = std::clamp(double(stoppedSemis) / 24.0, 0.0, 1.0);
        const double regNorm = std::clamp((n.midi - 55.0) / 36.0, 0.0, 1.0); // 0 = G3, 1 = G6

        strings[activeStr].torsionShare = curTorsion;
        strings[activeStr].torsionRatio = curTwRatio;
        strings[activeStr].dispCoeff = std::clamp(
            curDisp * (1.0 + 0.85 * stoppedFrac * stoppedFrac), -0.095, -0.008);

        // Organic human micro-wandering.
        const double white = noise();
        hiss += hissCoeff * (white - hiss);
        drift += driftCoeff * (noise() - drift);
        driftSmooth += driftSmoothCoeff * (drift - driftSmooth);
        const double bowWander = std::clamp(driftSmooth * 18.0, -0.026, 0.026);

        vibRateWalk += slowWalkCoeff * (noise() - vibRateWalk);
        vibRateDrift += walkSmoothCoeff * (vibRateWalk - vibRateDrift);
        vibAmpWalk += slowWalkCoeff * (noise() - vibAmpWalk);
        vibAmpDrift += walkSmoothCoeff * (vibAmpWalk - vibAmpDrift);
        pitchDriftWalk += slowWalkCoeff * (noise() - pitchDriftWalk);
        pitchDrift += walkSmoothCoeff * (pitchDriftWalk - pitchDrift);

        Technique noteTechnique = VIOLIN_TECHNIQUE;
        noteTechnique.spiccatoContact *= curContactVar;
        noteTechnique.heldStaccato *= curContactVar;
        noteTechnique.tremoloHz *= curContactVar;
        noteTechnique.trillHz *= curContactVar;
        noteTechnique.pizzPoint *= (0.94 + 0.12 * (curContactVar - 0.90) / 0.20);
        noteTechnique.colLegnoPoint *= curContactVar;
        noteTechnique.pizzDecay *= curTexVar;
        noteTechnique.pluckLevel *= curForceVar;

        // Expression CC + velocity + lyrical note-internal phrasing arc (messa di voce!).
        while (e + 1 < expr.size() && expr[e + 1].first <= t) ++e;
        double x = expr.empty() ? 96.0 : double(expr[e].second);
        if (e + 1 < expr.size() && t > expr[e].first)
            x += (expr[e + 1].second - x) * double(t - expr[e].first) / double(expr[e + 1].first - expr[e].first);
        if (live && live->expression() >= 0) x = live->expression() * 96.0;
        express += (x / 96.0 - express) * exprCoeff;

        const bool lyricalArc = (n.art == SUSTAIN || n.art == LEGATO || n.art == VIBRATO
                              || n.art == SORDINO || n.art == TASTO || n.art == PONTICELLO);
        double noteArc = 1.0;
        if (lyricalArc) {
            if (!live && dur > 0.30) {
                // Asymmetric emotional bloom peaking around 44% of note length, relaxing into tail.
                const double bloomDepth = std::clamp(0.14 + 0.12 * std::min(dur, 2.0) * 0.5, 0.14, 0.26);
                const double peakShape = std::sin(PI * std::pow(uNote, 0.85));
                noteArc = (1.0 - 0.48 * bloomDepth) + bloomDepth * peakShape;
                if (last) noteArc *= (1.0 - 0.14 * std::pow(uNote, 2.4)); // graceful phrase cadence
            } else if (live) {
                noteArc = 0.96 + 0.08 * std::sin(age * 1.15);
            }
        }
        const double dynamicContour = std::clamp(noteArc * melodicLean, 0.72, 1.32);

        const double velNorm = std::clamp(n.vel / 127.0, 0.0, 1.0);
        // Per SWAM: velocity steers energy & attack weight; expression drives dynamic bloom.
        const double want = (0.28 + 0.72 * velNorm) * (0.30 + 0.70 * k[0]) * express * dynamicContour;
        level = level < 0.0 ? want : level + (want - level) * levelCoeff;

        // Physical pitch progression: smooth finger stops, portamento slides, agile human trills.
        double slideSpeedNorm = 0.0;
        if (n.art == TRILL) {
            const double trillWarm = std::clamp(0.76 + since / 0.24, 0.76, 1.0);
            const double effTrillHz = noteTechnique.trillHz * trillWarm * trillJitter;
            trillPhase += effTrillHz / sr;
            if (trillPhase >= 1.0) {
                trillPhase -= 1.0;
                trillJitter = 0.93 + 0.14 * 0.5 * (noise() + 1.0);
            }
            const int targetStep = (trillPhase < 0.52) ? 0 : 1;
            if (targetStep != trillStep) {
                trillStep = targetStep;
                pitchFrom = pitch;
                pitchTo = n.midi + (trillStep ? 2.0 : 0.0);
                pitchTransitionStart = t;
                ascendingTransition = (trillStep == 1);
                pitchTransitionFrames = (ascendingTransition ? 0.010 : 0.0085) * sr;
                slidingPortamento = false;
                fingerDipEnv = ascendingTransition ? 0.62 : 0.35;
                if (ascendingTransition) fingerTapBurst = 0.7;
            }
        }
        if (pitchTransitionFrames > 0.0) {
            const double progress = std::clamp(double(t - pitchTransitionStart) / pitchTransitionFrames, 0.0, 1.0);
            double eased = smootherStep(progress);
            if (!slidingPortamento && ascendingTransition) eased = std::pow(eased, 0.85);
            pitch = pitchFrom + (pitchTo - pitchFrom) * eased;
            if (slidingPortamento) slideSpeedNorm = std::sin(PI * progress);
            if (progress >= 1.0) {
                pitch = pitchTo;
                pitchTransitionFrames = 0.0;
                slidingPortamento = false;
            }
        } else if (n.art != TRILL) {
            pitch = n.midi;
        }

        // Register- & phrase-coupled continuous expressive vibrato.
        const double length = dur > 0.0 ? dur : 1.0;
        if (!curves[i].empty()) {
            if ((t & 31) == 0) {
                cents = curveAt(curves[i].data(), int(curves[i].size() / 2),
                    live ? (since < 8.0 ? since : 4.0 + std::fmod(since - 4.0, 4.0)) / 8.0
                         : std::min(1.0, since / length));
            }
        } else if (!pluck) {
            // Warm slightly slower arm vibrato on G/D; quicker shimmering wrist vibrato on high E!
            const double regRateScale = 0.90 + 0.22 * regNorm;
            const double regDepthScale = 1.08 - 0.30 * regNorm; // narrower in cents on high E (no siren!)
            const double arcFactor = lyricalArc ? std::clamp((dynamicContour - 0.72) / 0.50, 0.0, 1.0) : 0.5;
            const double vibRate = (4.6 + 2.2 * k[3]) * regRateScale
                                 * (0.91 + 0.17 * arcFactor)
                                 * (1.0 + 0.075 * std::clamp(vibRateDrift * 4.5, -1.0, 1.0));
            vibPhase += 2.0 * PI * vibRate / sr;
            if (vibPhase >= 2.0 * PI) vibPhase -= 2.0 * PI;

            const double vibWave = std::sin(vibPhase) + 0.06 * std::cos(2.0 * vibPhase);
            const double vibAllowed = (n.art == STACCATO || n.art == SPICCATO || n.art == RUNS
                                    || n.art == TREMOLO || n.art == TRILL) ? 0.0 : curStyle.vib;
            const bool longEnough = live != nullptr || slurred || dur > 0.22;
            double tgtVibEnv = (vibAllowed > 0.01 && longEnough && k[2] > 0.005) ? 1.0 : 0.0;
            if (!slurred && age < 0.080) tgtVibEnv = 0.0;
            if (fingerDipEnv > 0.1) tgtVibEnv *= (1.0 - 0.40 * fingerDipEnv);
            if (slidingPortamento) tgtVibEnv *= (1.0 - 0.72 * slideSpeedNorm);
            if (lyricalArc && !live && dur > 0.35)
                tgtVibEnv *= (0.48 + 0.62 * std::sin(PI * std::pow(uNote, 0.78)));

            const double vibTau = (tgtVibEnv > vibEnv) ? (slurred ? 0.065 : 0.130) : 0.055;
            vibEnv += (tgtVibEnv - vibEnv) * (1.0 - std::exp(-1.0 / (sr * vibTau)));

            const double vibDepth = 31.0 * k[2] * vibAllowed * regDepthScale
                                  * (0.72 + 0.42 * std::clamp(level, 0.0, 1.0))
                                  * (1.0 + 0.16 * std::clamp(vibAmpDrift * 4.5, -1.0, 1.0));
            const double driftCents = isOpenString ? 0.0 : std::clamp(pitchDrift * 15.0, -3.0, 3.0);
            const double settleCents = attackIntonation * std::exp(-age / 0.045);
            cents = vibEnv * vibDepth * vibWave + driftCents + settleCents;
        } else {
            cents = 0.0;
        }

        bend += (cents - bend) * bendCoeff;
        const double tension = (n.art == PIZZICATO)
            ? (0.08 + 0.14 * velNorm) * std::exp(-since / 0.032) : 0.0;
        const double f = 440.0 * std::pow(2.0, (pitch + tension + bend / 100.0 - 69.0) / 12.0);

        if (trace) {
            if ((t - begin) % 480 == 0 && t < phraseEnd) {
                trace->push_back(float(double(t) / sr));
                trace->push_back(float(pitch + tension + bend / 100.0));
            }
            continue;
        }

        // Exact physical triangular pluck initialization once on frame 0.
        if (pluck && !pluckedInit) {
            pluckedInit = true;
            const double pBeta = (n.art == PIZZICATO) ? noteTechnique.pizzPoint : noteTechnique.colLegnoPoint;
            const double lpInit = (n.art == PIZZICATO)
                ? std::clamp(prof.pizzLpHz * (0.75 + 0.45 * velNorm), 2000.0, effSr * 0.40)
                : std::clamp(7400.0 * (0.85 + 0.30 * k[6]), 3600.0, effSr * 0.42);
            const double brP = std::exp(-2.0 * PI * lpInit / effSr);
            const double nutHz = isOpenString ? 24000.0 : (13000.0 - 4200.0 * stoppedFrac);
            const double nutP = std::exp(-2.0 * PI * std::min(nutHz, effSr * 0.44) / effSr);
            const double o = 2.0 * PI * f / effSr;
            const double brD = std::atan2(brP * std::sin(o), 1.0 - brP * std::cos(o)) / o;
            const double nutD = std::atan2(nutP * std::sin(o), 1.0 - nutP * std::cos(o)) / o;
            const double dD = String::allpassPhaseDelay(strings[activeStr].dispCoeff, o);
            const double initLoop = std::max(6.0, effSr / f - brD - nutD - dD);
            const double widthSec = (n.art == PIZZICATO)
                ? (0.00054 - 0.00024 * velNorm) : 0.00009;
            const double pluckAmp = (n.art == PIZZICATO ? 0.68 : 0.50)
                                  * std::pow(velNorm, 1.30) * noteTechnique.pluckLevel;
            strings[activeStr].initPluck(initLoop, pBeta, pluckAmp, widthSec * effSr);
            strBeta[activeStr] = pBeta;
            strLoop[activeStr] = initLoop;
        }

        // Bow envelopes & continuous phrase-level bow motion.
        const double stopAt = bowStopTime(n.art, curStyle, dur, live != nullptr, releaseAt >= 0,
                                          double(releaseAt - (long long)at(n.start)) / sr, noteTechnique);
        const bool lifted = last && since > stopAt;
        const double env = bowEnvelope(n.art, curStyle, STYLE[p[0].art].att, n.vel, age, since, stopAt, lifted, noteTechnique);
        const bool usesPhraseBow = (n.art == SUSTAIN || n.art == LEGATO || n.art == VIBRATO
                                 || n.art == SORDINO || n.art == PONTICELLO || n.art == TASTO
                                 || n.art == RUNS);

        double strokeSpeed = 1.0, strokeForce = 1.0;
        if (usesPhraseBow && !pluck) {
            if (reversing) {
                revPhase += 1.0 / std::max(1.0, sr * revDur);
                if (revPhase >= 1.0) {
                    reversing = false;
                    bowDir = -bowDir;
                    bowStrokeAge = 0.0;
                    ++bowReversalCount;
                    currentBowLen = VIOLIN_TECHNIQUE.bowSeconds
                                  * (0.86 + 0.28 * 0.5 * (noise() + 1.0));
                }
            } else {
                bowStrokeAge += 1.0 / sr;
                if (n.art != RUNS && bowStrokeAge >= currentBowLen) {
                    reversing = true;
                    revPhase = 0.0;
                    revDur = 0.048;
                }
            }
            const double dirVal = reversing ? bowDir * std::cos(PI * std::min(1.0, revPhase)) : bowDir;
            const double revDip = reversing ? (1.0 - 0.22 * std::sin(PI * std::min(1.0, revPhase))) : 1.0;
            const double revCatch = (!reversing && bowReversalCount > 0)
                ? (1.0 + 0.16 * std::exp(-bowStrokeAge / 0.030)) : 1.0;
            const double artSpeedScale = (n.art == TASTO) ? 1.32 : (n.art == SORDINO ? 0.92 : (n.art == RUNS ? 1.06 : 1.0));
            const double artForceScale = (n.art == TASTO) ? 0.62 : (n.art == SORDINO ? 0.84 : (n.art == PONTICELLO ? 0.72 : 1.0));
            // Attack weight reflects MIDI velocity (SWAM behavior).
            const double startBurst = (!slurred && n.art != TASTO && n.art != SORDINO)
                ? (1.0 + (0.10 + 0.24 * velNorm) * std::exp(-age / 0.024)) : 1.0;
            strokeSpeed = dirVal * artSpeedScale;
            strokeForce = artForceScale * revDip * revCatch * startBurst;
        } else {
            const Stroke st = bowStroke(n.art, since, dur, noteTechnique);
            strokeSpeed = st.speed;
            strokeForce = st.force;
            if (n.art == TREMOLO) {
                const double effTremHz = noteTechnique.tremoloHz * tremJitter;
                tremPhase += 2.0 * PI * effTremHz / sr;
                if (tremPhase >= 2.0 * PI) {
                    tremPhase -= 2.0 * PI;
                    tremJitter = 0.90 + 0.20 * 0.5 * (noise() + 1.0);
                }
                const double tremVel = std::sin(tremPhase) * (0.92 + 0.08 * std::sin(2.0 * tremPhase + 0.5));
                strokeSpeed *= tremVel;
                strokeForce = 0.82 + 0.24 * std::fabs(tremVel);
            }
        }

        const double fingerDipScale = 1.0 - (slidingPortamento ? 0.14 * slideSpeedNorm : 0.070 * fingerDipEnv);
        const double rockSpeed = 1.0 + std::clamp(0.0005 * bend, -0.012, 0.012);
        const double baseSpeedMag = (0.032 + 0.175 * level) * curSpeedVar;
        double speed = rockSpeed * baseSpeedMag * env * strokeSpeed * fingerDipScale
                     * (1.0 + bowWander);

        // Dynamic bow contact point (beta): moves closer to bridge on ff swells,
        // and physically stays wider relative to shortened string length in high positions!
        const double dynBetaScale = 1.14 - 0.28 * std::clamp(level, 0.0, 1.1);
        const double stopBetaScale = 1.0 + 0.34 * stoppedFrac * stoppedFrac;
        const bool fixedBeta = (tgtStyle.beta > 0.0);
        double beta = (fixedBeta ? tgtStyle.beta : (0.098 + 0.140 * k[5] + curBetaVar))
                    * curStrBeta * (fixedBeta ? 1.0 : dynBetaScale) * (fixedBeta ? 1.0 : stopBetaScale)
                    * (1.0 + std::clamp(1.6 * bowWander, -0.07, 0.07));
        if (n.art == PONTICELLO) beta = std::clamp(beta, 0.036, 0.060);
        else if (n.art == TASTO) beta = std::clamp(beta, 0.22, 0.31);
        else beta = std::clamp(beta, 0.055 + 0.055 * regNorm, 0.38);
        if (pluck) beta = (n.art == PIZZICATO) ? noteTechnique.pizzPoint : noteTechnique.colLegnoPoint;

        // Interactive Bow Compensation + elastic Spiccato bounce.
        double forceEnv = env;
        if (n.art == SPICCATO) {
            const double uSp = noteTechnique.spiccatoContact > 0.0
                ? since / noteTechnique.spiccatoContact : 1.0;
            forceEnv = (uSp >= 0.0 && uSp < 1.0)
                ? std::pow(std::sin(PI * std::min(1.0, uSp * 0.92 + 0.05)), 0.65)
                : 0.0;
        } else if (n.art != TASTO && n.art != SORDINO && !lifted) {
            forceEnv = std::max(env, 0.85 * std::min(1.0, age / 0.011));
        }

        // Balance bow force cleanly across G3..E7 using string impedance & Helmholtz wedge center.
        const double registerEase = std::pow(std::min(1.0, 560.0 / f), HIGH_EASE);
        double force = pluck ? 0.0
            : (FORCE_LO + 0.54 * k[4]) * curStyle.press * curStrPress
              * baseSpeedMag / (0.85 * beta)
              * forceEnv * strokeForce * curForceVar * fingerDipScale
              * (1.0 + 0.16 * crossCatchEnv * crossCatchStrength)
              * registerEase;

        if (!pluck && n.art != MARCATO) {
            const double maxSafe = 0.98 * (baseSpeedMag / std::max(0.05, beta));
            const double minSafe = 0.14 * (baseSpeedMag / std::max(0.05, beta));
            if (force > maxSafe) force = maxSafe + 0.22 * (force - maxSafe);
            if (!lifted && n.art != TASTO && env > 0.35 && force < minSafe)
                force = minSafe + 0.5 * (force - minSafe);
        }

        const double grit = std::clamp((k[4] - 0.5) * 2.0, 0.0, 1.0);
        const double bite = slurred
            ? (0.26 * crossCatchEnv * crossCatchStrength)
            : ((0.45 + curStyle.accent) * std::exp(-age / 0.022));
        const double grain = hiss * (0.008 + 0.14 * grit) * std::min(curStyle.noise, 1.4) * (1.0 + 0.6 * bite);
        if (lifted) {
            const double c = std::min(1.0, env / 0.30);
            force *= c * c;
        }
        strings[activeStr].grip.v0 = std::max(0.028, (0.095 * curRosin) - 0.045 * grit);

        // Register-calibrated reflection bandwidth (warm wound G/D, pure silky E!).
        const double hairWidthFactor = 1.0 - 0.26 * stoppedFrac * stoppedFrac;
        const double vibDamp = 1.0 - 0.010 * std::clamp(std::fabs(bend) / 30.0, 0.0, 1.0);
        double lpHz = curLpHz * hairWidthFactor * (0.86 + 0.30 * k[6]) * (0.86 + 0.28 * level) * vibDamp;
        if (n.art == PIZZICATO) lpHz = prof.pizzLpHz * (0.76 + 0.42 * velNorm) * (0.88 + 0.24 * k[6]);
        else if (n.art == COLLEGNO) lpHz = 7400.0 * (0.85 + 0.30 * k[6]);
        else if (n.art == PONTICELLO) lpHz *= 1.32;
        else if (n.art == TASTO) lpHz *= 0.78;
        lpHz = std::clamp(lpHz, 1900.0, effSr * 0.40);
        const double brPole = std::exp(-2.0 * PI * lpHz / effSr);

        double nutHz = isOpenString ? 22000.0 : (13000.0 - 4800.0 * stoppedFrac);
        double nutGain = isOpenString ? 0.9996 : (0.9968 - 0.0028 * stoppedFrac);
        if (fingerDipEnv > 0.005) {
            nutHz *= (1.0 - 0.76 * fingerDipEnv);
            nutGain *= (1.0 - 0.055 * fingerDipEnv);
        }
        if (slidingPortamento) {
            nutHz = std::min(nutHz, 5800.0);
            nutGain *= (1.0 - 0.018 * slideSpeedNorm);
        }
        nutHz = std::clamp(nutHz, 1800.0, effSr * 0.43);
        const double nutPole = std::exp(-2.0 * PI * nutHz / effSr);

        const double o = 2.0 * PI * f / effSr;
        const double brDelay = std::atan2(brPole * std::sin(o), 1.0 - brPole * std::cos(o)) / o;
        const double nutDelay = std::atan2(nutPole * std::sin(o), 1.0 - nutPole * std::cos(o)) / o;
        const double dispDelay = String::allpassPhaseDelay(strings[activeStr].dispCoeff, o);
        const double loop = std::max(6.0, effSr / f - brDelay - nutDelay - dispDelay);

        double baseGain = std::exp(-curDecayRate / std::max(120.0, f));
        if (n.art == STACCATO && since > noteTechnique.heldStaccato && !lifted) {
            baseGain *= 0.945;
            nutGain *= 0.965;
        }
        const double freeRing = pluckRing(n.art, f, noteTechnique);
        const double adjFreeRing = isOpenString
            ? std::min(0.9992, std::pow(freeRing, 1.0 / prof.openRingDecay))
            : freeRing;
        const double brGain = (pluck || lifted) ? adjFreeRing : baseGain;

        if (strBowWeight[activeStr] < 1.0)
            strBowWeight[activeStr] = std::min(1.0, strBowWeight[activeStr] + crossAttStep);
        const double effSpeed = speed * (0.55 + 0.45 * strBowWeight[activeStr]);
        const double effForce = force * strBowWeight[activeStr];

        const double tapDrive = fingerTapBurst * white * 0.010 * std::clamp(level, 0.25, 1.0);
        fingerTapBurst *= (1.0 - 1.0 / std::max(1.0, sr * 0.004));
        fingerTap += fingerTapCoeff * (fingerWood.run(tapDrive) - fingerTap);
        const double chuffRaw = attackChuff.run(white);
        const double chuff = pluck ? 0.0 : chuffRaw * (0.0028 * bite * std::min(1.5, effForce * 2.2) * curStyle.noise);
        const double hit = fingerTap + chuff;

        if (!havePrev) {
            prevSpeed = effSpeed; prevForce = effForce; prevLoop = loop; prevBeta = beta;
            havePrev = true;
        }

        // Update active string with dynamic 2x / 4x oversampling & 4th-order Butterworth AA.
        double y = 0.0;
        if (os > 1) {
            const double subHit = hit / double(os);
            const double invOs = 1.0 / double(os);
            for (int s = 1; s <= os; ++s) {
                const double frac = double(s) * invOs;
                const double ys = strings[activeStr].run(
                    prevLoop + (loop - prevLoop) * frac,
                    prevBeta + (beta - prevBeta) * frac,
                    brPole, nutPole, twCoeff, brGain, nutGain,
                    prevSpeed + (effSpeed - prevSpeed) * frac,
                    prevForce + (effForce - prevForce) * frac,
                    grain, subHit);
                y = aa2.run(aa1.run(ys));
            }
        } else {
            y = strings[activeStr].run(loop, beta, brPole, nutPole, twCoeff, brGain, nutGain,
                                       effSpeed, effForce, grain, hit);
        }

        strLoop[activeStr] = loop;
        strBeta[activeStr] = beta;
        strBrPole[activeStr] = brPole;
        strNutPole[activeStr] = nutPole;
        strBrGain[activeStr] = baseGain;
        strNutGain[activeStr] = nutGain;
        strRingGain[activeStr] = std::min(0.994, std::pow(baseGain, 2.2)); // crisp clean cross-mute ring
        strLastSpeed[activeStr] = effSpeed;
        strLastForce[activeStr] = effForce;
        prevSpeed = effSpeed; prevForce = effForce; prevLoop = loop; prevBeta = beta;

        // Release crossed strings with matching AA filter (zero phase mismatch during handoff!).
        for (int sIdx = 0; sIdx < 4; ++sIdx) {
            if (sIdx == activeStr || !strRinging[sIdx]) continue;
            strRingAge[sIdx] += 1.0 / sr;
            if (strBowWeight[sIdx] > 0.0)
                strBowWeight[sIdx] = std::max(0.0, strBowWeight[sIdx] - strCrossRelStep[sIdx]);
            const double rf = strLastForce[sIdx] * strBowWeight[sIdx];
            const double rs = strLastSpeed[sIdx] * (0.4 + 0.6 * strBowWeight[sIdx]);
            const double rg = rf > 1e-5 ? strBrGain[sIdx] : strRingGain[sIdx];
            double rOut = 0.0;
            if (os > 1) {
                for (int s = 0; s < os; ++s) {
                    const double rsmp = strings[sIdx].run(strLoop[sIdx], strBeta[sIdx], strBrPole[sIdx],
                        strNutPole[sIdx], twCoeff, rg, strNutGain[sIdx], rs, rf, 0.0, 0.0);
                    rOut = ringAa[sIdx].run(rsmp);
                }
            } else {
                rOut = strings[sIdx].run(strLoop[sIdx], strBeta[sIdx], strBrPole[sIdx],
                    strNutPole[sIdx], twCoeff, rg, strNutGain[sIdx], rs, rf, 0.0, 0.0);
            }
            y += rOut;
            strEnergy[sIdx] = std::max(std::fabs(rOut), strEnergy[sIdx] * energyDecay);
            if (strBowWeight[sIdx] <= 0.0 && strRingAge[sIdx] > 0.012 && strEnergy[sIdx] < 1e-5)
                strRinging[sIdx] = false;
        }

        // Register-calibrated bridge radiation bandwidth (warmer on low G, silky pure on high E).
        double cut = (6800.0 + 1800.0 * regNorm + 2400.0 * k[6] * (0.22 + 0.78 * level))
                   * curSpecCut * curStyle.bright;
        if (n.art == PIZZICATO) cut *= 0.88;
        else if (n.art == COLLEGNO) cut *= 1.15;
        cut = std::clamp(cut, 1900.0, std::min(15500.0, sr * 0.44));
        const double c = std::exp(-2.0 * PI * cut / sr);
        tone = (1.0 - c) * y + c * tone;
        low += lowCoeff * (tone - low);

        const double pontTone = 1.25 * (tone - 0.52 * low);
        y = tone + pontMix * (pontTone - tone);
        const double mutedTone = 1.38 * muteCore.run(muteBridgeNotch.run(muteLp.run(y)));
        y += muteMix * (mutedTone - y);

        if (n.art == PIZZICATO && since < 0.005) {
            y += fingerWood.run(white) * 0.045 * velNorm * std::exp(-since / 0.0014);
        } else if (n.art == COLLEGNO) {
            const double woodHit1 = since < 0.006 ? std::exp(-since / 0.0013) : 0.0;
            const double dt2 = since - colBounceTime;
            const double woodHit2 = (dt2 >= 0.0 && dt2 < 0.006) ? 0.36 * std::exp(-dt2 / 0.0012) : 0.0;
            y += colWoodBp.run(white) * 0.24 * velNorm * (woodHit1 + woodHit2);
        }

        // Rosin air texture scaled gentler at extreme high register (pure singing silver E!).
        if (!pluck) {
            const double slipTexture = strings[activeStr].grip.slipping ? 1.0 : 0.16;
            const double proxGain = std::clamp(0.13 / beta, 0.58, 1.75);
            const double highAirEase = 1.0 - 0.38 * regNorm * regNorm;
            const double rosinNoise = rosinAir.run(white);
            y += rosinNoise * std::sqrt(std::max(0.0, std::fabs(effSpeed) * effForce))
               * (0.0034 + 0.015 * grit * grit) * (0.68 + 0.95 * bite)
               * curStyle.noise * slipTexture * proxGain * highAirEase * curTexVar;
            y += chuff * 0.40;
        }

        fingerDipEnv *= fingerDipDecay;
        crossCatchEnv *= crossCatchDecay;

        y *= (0.35 + 0.65 * express) * (0.2 + 0.8 * k[1]) * (pluck ? 1.32 : 1.0)
           * std::min(1.0, double(total - t) / (0.03 * sr));
        pan += (n.pan - pan) * panCoeff;
        const double angle = std::clamp(pan / 128.0, 0.0, 1.0) * (PI * 0.5);
        const float l = float(y * std::cos(angle) * 1.414);
        const float rr = float(y * std::sin(angle) * 1.414);
        if (!live) { out[2 * t] += l; out[2 * t + 1] += rr; continue; }
        const int state = live->push(l, rr);
        if (state == 2) break;
        if (state == 1 && releaseAt < 0) { releaseAt = (long long)t; total = t + 2 * sr; }
        if (pluck && since > 2.6) break;
    }
}
}