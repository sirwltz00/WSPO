// VIOLIN: its acoustic identity. Per-articulation values, crisp bow/string rosin friction,
// string losses by register, stiffness dispersion, damped torsion, finger-flesh nut damping,
// 4-string physical legato & crossing engine, continuous expressive vibrato, Q-normalized
// cubic open-string sympathy, modal Stradivarius-inspired body & directional stereo radiation.
// Playing techniques live in articulations/bowed_strings.h.
#pragma once
#include "../articulations/bowed_strings.h"
#include <vector>

namespace wspo {
// att, rel, hold, accent, vib, beta, press, bright, noise, ring
const Style STYLE[15] = {
    {.026,.090,1.00,0.16,0.65,0.000,1.02,1.02,0.95,.95},  // SUSTAIN: crisp catch, singing body
    {.020,.085,1.00,0.04,0.85,0.000,0.98,1.00,0.72,.95},  // LEGATO: fluid, connected, lyrical
    {.032,.110,1.00,0.14,1.25,0.000,1.02,1.02,0.95,.95},  // VIBRATO: lush singing solo tone
    {.006,.028,0.38,0.48,0.00,0.000,1.14,1.08,1.25,.96},  // STACCATO: crisp stopped bite
    {.003,.020,0.15,0.72,0.00,0.000,0.92,1.16,2.10,.99},  // SPICCATO: elastic off-string bounce
    {.012,.045,0.86,0.28,0.32,0.000,1.04,1.03,1.10,.95},  // DETACHE: clear separate strokes
    {.005,.065,0.78,0.82,0.65,0.000,1.24,1.14,1.65,.95},  // MARCATO: heroic martele bite
    {.001,.020,0.00,0.00,0.00,0.000,1.00,0.85,0.00,.994}, // PIZZICATO: woody plucked ring
    {.065,.130,1.00,0.00,0.75,0.000,0.85,0.38,0.48,.95},  // SORDINO: muted velvety bridge
    {.016,.065,1.00,0.18,0.00,0.000,0.96,1.00,1.85,.95},  // TREMOLO: shimmering light tip
    {.018,.065,1.00,0.00,0.15,0.000,1.00,1.02,0.88,.95},  // TRILL: agile finger clarity
    {.006,.028,0.96,0.06,0.00,0.000,1.00,1.05,0.78,.95},  // RUNS: steady bow, snappy left hand
    {.001,.020,0.00,0.00,0.00,0.000,1.00,1.18,0.00,.96},  // COLLEGNO: wooden battuto click
    {.030,.085,1.00,0.08,0.30,0.044,0.80,1.45,1.85,.95},  // PONTICELLO: glassy close-bridge shimmer
    {.068,.125,1.00,0.00,0.72,0.260,0.68,0.46,0.52,.95}   // TASTO: airy whisper over fingerboard
};

constexpr double BODY_GAIN = 0.80, FORCE_LO = 0.055, HIGH_EASE = 0.72;
constexpr Technique VIOLIN_TECHNIQUE = {0.062, 0.082, 6.8, 7.2, 0.13, 0.06, 0.38, 1.25, 196.0, 3.2};

// Distinct open-string identities. Higher lpHz keeps the bowed sawtooth corner
// genuinely sharp and stringy while natural register loss & flesh damping warm highs.
struct StringProfile {
    double lpHz;          // reflection lowpass corner in Hz (sample-rate independent)
    double spectralCut;   // radiation-side brightness multiplier
    double bowPressure;   // relative normal bow pressure
    double bowPosition;   // relative bow-to-bridge distance (beta multiplier)
    double torsionShare;  // fraction of friction impulse entering torsional waves
    double rosin;         // relative Stribeck knee velocity scale
    double dispersion;    // 1st-order allpass stiffness coefficient (negative = sharp partials)
    double decayRate;     // effective loop-loss rate constant (higher = faster decay)
    double pizzLpHz;      // plucked reflection lowpass corner (warm gut/synthetic decay)
    double openRingDecay; // natural unbowed decay time multiplier
};
constexpr StringProfile VIOLIN_STRINGS[4] = {
    {  6400.0, 0.92, 1.060, 1.032, 0.15, 1.06, -0.028, 5.2, 3400.0, 1.30 }, // G: wound, woody depth
    {  7600.0, 0.96, 1.030, 1.015, 0.16, 1.02, -0.022, 4.8, 3900.0, 1.25 }, // D: wound, rich core
    {  9000.0, 1.01, 1.000, 1.000, 0.17, 1.00, -0.020, 4.5, 4500.0, 1.20 }, // A: singing clarity
    { 11000.0, 1.08, 0.955, 0.972, 0.18, 0.95, -0.042, 4.2, 5200.0, 1.15 }  // E: steel, silver sheen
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

// Contextual fingering with hysteresis: during slurs (and around open-string boundaries
// like D5->E5->D5), stay on the current string when comfortably stopped rather than
// triggering unnecessary string crossings and open-string timbre pops.
inline int chooseViolinString(int midi, int prevString, bool slurred) {
    constexpr int open[4] = {55, 62, 69, 76};
    if (prevString >= 0 && prevString < 4) {
        const int prevStop = midi - open[prevString];
        if (slurred && prevStop >= 1 && prevStop <= 14) return prevString;
        if (!slurred && prevStop >= 1 && prevStop <= 10) return prevString;
        // Prefer open string only if the note IS an open string and we aren't mid-slur.
        if (!slurred && (midi == 55 || midi == 62 || midi == 69 || midi == 76))
            return violinStringIndex(midi);
    }
    // Outside hysteresis, prefer lowest comfortable position avoiding awkward open E/A/D pops.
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

// Exact-peak-gain 2-pole RBJ bandpass resonator: mathematically isomorphic to
// structural-acoustic modal admittance H(w) = sum A_k (jw/Q) / (w_k^2 - w^2 + jw w_k/Q).
// Same sign between adjacent modes yields authentic anti-resonance notches;
// opposite sign links adjacent peaks smoothly.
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

// Broad, low-Q biquad filters for body contour, mute, anti-aliasing and noise coloring.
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

// Kept for external API compatibility (matches the calibrated Cremonese modal layout).
inline std::vector<Mode> bodyModes(int ch, double r) {
    const double side = ch == 0 ? -1.0 : 1.0;
    std::vector<Mode> modes;
    auto add = [&](double f, double q, double gain, double panBias = 0.0) {
        if (f >= r * 0.44) return;
        modes.emplace_back(f, q, gain * (1.0 + side * panBias), r);
    };
    add(276,  8.5, 0.80,  0.00); // A0
    add(406, 12.5, 0.11, -0.03); // CBR
    add(468, 10.5, 0.68, -0.06); // B1-
    add(546, 10.0, 0.86,  0.06); // B1+
    add(775, 10.5, 0.28, -0.08);
    add(895, 12.0, 0.26,  0.08);
    add(1035,13.5, 0.17, -0.05);
    add(1185,14.0, 0.19,  0.05);
    add(1320, 2.6, 0.22, -0.02);
    add(1340,11.5, 0.29, -0.06);
    add(1510,13.0, 0.25,  0.06);
    add(1695,12.5, 0.28, -0.07);
    add(1890,10.5, 0.30,  0.07);
    add(2550, 1.45,0.74,  0.05); // broad bridge hill
    add(3420, 2.8, 0.30,  0.07); // bridge rocking arch
    return modes;
}

// Cremonese-inspired violin body radiation model:
// - 85%+ of energy radiates through exact-gain modal wood resonances (creating REAL
//   peaks and -12..-15 dB anti-resonance valleys instead of a flat dry sawtooth!).
// - Deep valleys at 350-420 Hz and 640-720 Hz + restrained 1 kHz eliminate boxy/nasal synth tone.
// - Steep modal slopes turn pitch vibrato into unmistakable organic spectral & amplitude vibrato.
// - Phase-coherent directional stereo (NO L/R frequency detuning beats!).
// - Ultra-subtle intimate wood-room early reflections remove sterile DI dryness.
struct Body {
    Delay open[2][4];
    double soft[2][4] = {}, openLength[4], openGain[4], openInGain[4], openCoeff[4];
    double openDcX[2] = {}, openDcY[2] = {};
    double high[2] = {}, before[2] = {};
    std::vector<ViolinMode> modes[2];
    std::vector<ViolinPeak> contour[2];
    ViolinHighPass directLowCut[2];
    ViolinLowPass directHighCut[2];
    ViolinHighPass bodySubCut[2];
    ViolinLowPass earlyLp[2];
    std::vector<float> earlyBuf[2];
    size_t earlyLen = 0, earlyPos = 0;
    size_t earlyTap[2][4] = {};
    double earlyGain[2][4] = {};
    double h, openDcPole;

    explicit Body(int sr)
        : directLowCut{ViolinHighPass(300.0, 0.707, sr), ViolinHighPass(300.0, 0.707, sr)},
          directHighCut{ViolinLowPass(11500.0, 0.707, sr), ViolinLowPass(11500.0, 0.707, sr)},
          bodySubCut{ViolinHighPass(205.0, 0.75, sr), ViolinHighPass(205.0, 0.75, sr)},
          earlyLp{ViolinLowPass(4600.0, 0.707, sr), ViolinLowPass(4600.0, 0.707, sr)},
          h(std::exp(-2.0 * PI * 180.0 / sr)),
          openDcPole(std::exp(-2.0 * PI * 65.0 / sr)) {
        // Q-normalized cubic sympathetic open strings (G3, D4, A4, E5).
        constexpr double openRt60[4] = {2.20, 2.00, 1.80, 1.50};
        constexpr double openDampHz[4] = {3800.0, 4400.0, 5200.0, 6400.0};
        constexpr double targetSymPeak = 0.22; // -13 dB whisper of living sympathetic bloom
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

        // Exact modal bank (shared modal pitches across L/R, directional gain variation only!).
        for (int ch = 0; ch < 2; ++ch) {
            const double side = ch == 0 ? -1.0 : 1.0;
            auto add = [&](double f, double q, double gain, double panBias = 0.0) {
                if (f >= sr * 0.43) return;
                modes[ch].emplace_back(f, q, gain * (1.0 + side * panBias), double(sr));
            };

            // Signature doublet + cavity air (deep anti-resonance valleys between them!).
            add(276.0,  8.5, 0.80,  0.00); // A0: omnidirectional warm chest
            add(406.0, 12.5, 0.11, -0.03); // CBR: weak tucked radiator
            add(468.0, 10.5, 0.68, -0.06); // B1-: lower corpus dipole
            add(546.0, 10.0, 0.86,  0.06); // B1+: singing upper corpus peak

            // Smooth woody mid-corpus continuum + irregular spruce/maple wood grain modes.
            add(1320.0,  2.6, 0.22, -0.02); // subtle wood-body continuum (prevents combiness)
            add(775.0,  10.5, 0.28, -0.08);
            add(895.0,  12.0, 0.26,  0.08);
            add(1035.0, 13.5, 0.17, -0.05); // restrained 1 kHz (Cremonese anti-nasality)
            add(1185.0, 14.0, 0.19,  0.05);
            add(1340.0, 11.5, 0.29, -0.06);
            add(1510.0, 13.0, 0.25,  0.06);
            add(1695.0, 12.5, 0.28, -0.07);
            add(1890.0, 10.5, 0.30,  0.07);

            // Luminous vocal Bridge Hill: primary solo-violin projection & brilliance.
            add(2550.0,  1.45, 0.74,  0.05); // broad singing bridge arch
            add(2280.0, 11.0,  0.14, -0.07); // organic ripple across the hill
            add(2820.0, 13.0,  0.16,  0.08);
            add(3140.0, 14.5,  0.12, -0.06);
            add(3420.0,  2.8,  0.30,  0.07); // bridge rocking brilliance

            // Diffuse upper plate mode forest extending smoothly to 11.5 kHz.
            Noise plateRand{0x4D71u}; // deterministic shared frequencies (zero L/R beating!)
            for (double f = 3780.0; f < std::min(11800.0, sr * 0.42); f *= 1.115) {
                const double env = std::pow(3780.0 / f, 0.62);
                const double mag = (0.095 * env) * (0.78 + 0.44 * 0.5 * (plateRand() + 1.0));
                const double freq = f * (1.0 + 0.012 * plateRand());
                const double q = 11.5 + 8.5 * std::log2(f / 3700.0) + 2.0 * plateRand();
                const double panBias = 0.11 * plateRand();
                const double polarity = plateRand() < 0.0 ? -1.0 : 1.0;
                add(freq, std::max(7.0, q), polarity * mag, panBias);
            }

            // Gentle final acoustic contour (never kills resonant character).
            contour[ch].emplace_back(1080.0, -1.2, 1.05, sr); // tames residual hollow honk
            contour[ch].emplace_back(2650.0,  1.2, 0.78, sr); // singing violin projection
            contour[ch].emplace_back(5200.0,  0.6, 0.90, sr); // delicate bow-hair sheen
            contour[ch].emplace_back(10500.0,-2.0, 0.75, sr); // natural air taper
        }

        // Ultra-subtle intimate wooden-chamber early reflections (dry & mix-ready).
        earlyLen = size_t(sr * 0.032) + 8;
        constexpr double tapMs[2][4] = {
            { 4.1,  9.7, 15.3, 22.8},
            { 5.3, 11.4, 17.9, 25.1}
        };
        constexpr double tapG[2][4] = {
            { 0.048, -0.035,  0.026, -0.018},
            { 0.044, -0.032,  0.024, -0.016}
        };
        for (int ch = 0; ch < 2; ++ch) {
            earlyBuf[ch].assign(earlyLen, 0.0f);
            for (int k = 0; k < 4; ++k) {
                earlyTap[ch][k] = std::min(earlyLen - 1, std::max<size_t>(1, size_t(sr * tapMs[ch][k] * 0.001)));
                earlyGain[ch][k] = tapG[ch][k];
            }
        }
    }

    void process(std::vector<float>& m) {
        const size_t frames = m.size() / 2;
        for (size_t f = 0; f < frames; ++f) {
            // Slight cross-feed into sympathetic strings keeps hard-panned violins glowing.
            const double inL = m[2 * f];
            const double inR = m[2 * f + 1];
            const double symMix = 0.25 * (inL + inR);
            double frameOut[2] = {0.0, 0.0};

            for (int c = 0; c < 2; ++c) {
                double x = c == 0 ? inL : inR;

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

                // Small phase-coherent direct bridge residual (0.15) keeps attack snap crisp
                // while letting modal wood resonances define ~85%+ of the violin's timbre!
                high[c] = h * (high[c] + x - before[c]);
                before[c] = x;
                const double direct = directHighCut[c].run(directLowCut[c].run(0.11 * x + 0.05 * high[c]));

                double y = direct;
                for (auto& mode : modes[c]) y += mode.run(x);
                y = bodySubCut[c].run(y);
                for (auto& band : contour[c]) y = band.run(y);

                frameOut[c] = y;
            }

            // Store & tap subtle cross-channel intimate early reflections.
            for (int c = 0; c < 2; ++c) {
                earlyBuf[c][earlyPos] = float(earlyLp[c].run(frameOut[c]));
            }
            for (int c = 0; c < 2; ++c) {
                double er = 0.0;
                const int other = 1 - c;
                for (int k = 0; k < 4; ++k) {
                    const size_t idx = (earlyPos + earlyLen - earlyTap[c][k]) % earlyLen;
                    const double src = (k & 1) ? earlyBuf[other][idx] : earlyBuf[c][idx];
                    er += earlyGain[c][k] * src;
                }
                m[2 * f + c] = float(BODY_GAIN * (frameOut[c] + er));
            }
            if (++earlyPos >= earlyLen) earlyPos = 0;
        }
    }
};

// Crisp Stribeck rosin friction curve (Friedlander/MSW hyperbolic reflection function).
// Odd-symmetric so down-bow (+) and up-bow (-) behave identically.
struct Friction {
    bool slipping = false;
    double v0 = 0.095;
    double run(double dv, double force, double grain = 0.0) {
        const double mus = 1.22;
        const double mud = std::clamp(0.29 * (1.0 + 0.50 * grain), 0.16, 0.48);
        const double vEff = std::max(0.022, v0 * (1.0 + 0.20 * grain));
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

// Single physical bowed/plucked string waveguide with:
// - Bridge reflection lowpass + stiffness dispersion allpass
// - Nut/stopping-finger flesh-damping lowpass (open string = crisp, legato finger change = liquid!)
// - Guarded damped torsional waves for authentic bow rosin grip
// - Exact zero-DC band-limited periodic triangular pluck initializer
struct String {
    Delay neck, bridge, twistNeck, twistBridge;
    double lp = 0.0, nutLp = 0.0;
    double twLpB = 0.0, twLpN = 0.0;
    double dispX1 = 0.0, dispY1 = 0.0;
    Friction grip;
    double torsionShare = 0.17;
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

    // Zero-mean periodic band-limited rectangular velocity wave (exact d'Alembert
    // derivative of a triangular plucked string displacement at fraction p in (0,1)).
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
        const double b0 = amp * pluckWaveAt(0.0, p, wNorm);
        const double n0 = -amp * pluckWaveAt(p, p, wNorm);
        lp = dispX1 = dispY1 = b0;
        nutLp = n0;
    }

    double run(double loop, double beta, double brPole, double nutPole, double twCoeff,
               double brGain, double nutGain, double bow, double force, double grain, double hit) {
        const double bLen = std::max(1.5, loop * beta);
        const double nLen = std::max(1.5, loop * (1.0 - beta));
        const double in = readDelayCubic(bridge, bLen);

        // Bridge termination: loss, HF damping, and stiffness dispersion.
        lp = (1.0 - brPole) * brGain * in + brPole * lp;
        const double dispOut = dispCoeff * lp + dispX1 - dispCoeff * dispY1;
        dispX1 = lp;
        dispY1 = dispOut;
        const double br = -dispOut;

        // Nut / stopping-finger termination: bright on open strings, flesh-damped when stopped
        // or transiently weighted during finger drops, lifts, and slides.
        const double rawNut = readDelayCubic(neck, nLen);
        nutLp = (1.0 - nutPole) * nutGain * rawNut + nutPole * nutLp;
        const double nut = -nutLp;

        // Damped torsional waves (faded cleanly on extreme high notes so delay never clamps).
        const double tbLen = bLen / 5.2;
        const double tnLen = nLen / 5.2;
        const double activeTorsion = tbLen < 2.2
            ? torsionShare * std::clamp((tbLen - 1.5) / 0.7, 0.0, 1.0)
            : torsionShare;
        double tb = 0.0, tn = 0.0;
        if (activeTorsion > 1e-4 || std::fabs(twLpB) > 1e-6 || std::fabs(twLpN) > 1e-6) {
            const double rawTb = readDelayCubic(twistBridge, std::max(1.5, tbLen));
            const double rawTn = readDelayCubic(twistNeck, std::max(1.5, tnLen));
            twLpB += twCoeff * (rawTb - twLpB);
            twLpN += twCoeff * (rawTn - twLpN);
            tb = -0.60 * twLpB;
            tn = -0.60 * twLpN;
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

        // Transverse force signal incident on the bridge foot (crisp Helmholtz edge intact).
        return 0.88 * in + 0.12 * lp;
    }
};

// One bowed/plucked phrase: single note or slurred chain across 4 physical strings (G, D, A, E).
struct Offline { int push(float, float) { return 0; } double expression() const { return -1; } };
template <class Live = Offline>
void phrase(std::vector<float>& out, int sr, const std::vector<N>& p, int bpm, const float* k,
            const int* curve, int curveCount, Live* live = nullptr, std::vector<float>* trace = nullptr) {
    auto at = [&](int step) { return size_t((long long)step * sr * 15 / bpm); };
    size_t begin = at(p[0].start);
    const size_t phraseEnd = at(p.back().start + p.back().len);
    size_t total = phraseEnd + size_t(sr) * 7 / 10;
    const double phraseTotalDur = std::max(0.05, double(phraseEnd - begin) / sr);
    size_t i = 0;

    // 2x oversampling inside the nonlinear bowed-string loop with 4th-order Butterworth AA.
    const int os = sr <= 96000 ? 2 : 1;
    const double effSr = double(sr) * os;
    const double twCoeff = 1.0 - std::exp(-2.0 * PI * 2800.0 / effSr);
    ViolinLowPass aa1(0.40 * sr, 0.541196, effSr);
    ViolinLowPass aa2(0.40 * sr, 1.306563, effSr);

    // 4 physical strings (G, D, A, E) on the heap to keep audio-thread stack usage minimal.
    std::vector<String> strings(4);
    bool strRinging[4] = {};
    double strLoop[4] = {}, strBeta[4] = {}, strBrPole[4] = {}, strNutPole[4] = {};
    double strBrGain[4] = {}, strNutGain[4] = {}, strRingGain[4] = {};
    double strBowWeight[4] = {}, strLastSpeed[4] = {}, strLastForce[4] = {};
    double strEnergy[4] = {}, strRingAge[4] = {}, strPrevRaw[4] = {};
    double strCrossRelStep[4] = {};

    constexpr int openMidi[4] = {55, 62, 69, 76};
    int activeStr = chooseViolinString(p[0].midi, -1, p.size() > 1);
    strBowWeight[activeStr] = 1.0;

    Noise noise{uint32_t(p[0].midi * 7919 + p[0].start * 31 + 1)};
    double pitch = p[0].midi, pitchFrom = pitch, pitchTo = pitch;
    size_t pitchTransitionStart = begin;
    double pitchTransitionFrames = 0.0;
    bool slidingPortamento = false;
    bool ascendingTransition = false;
    int transitionJump = 0;

    double level = -1.0, tone = 0.0, low = 0.0, hiss = 0.0;
    double drift = 0.0, driftSmooth = 0.0;
    double pan = p[0].pan;
    double fingerDipEnv = 0.0, fingerTap = 0.0;
    double fingerTapBurst = 0.0;
    double crossCatchEnv = 0.0, crossCatchStrength = 0.0;
    double crossAttStep = 1.0;

    // Continuous phrase-level bow direction & stroke tracking (survives slurs seamlessly!).
    double bowStrokeAge = 0.0;
    double currentBowLen = VIOLIN_TECHNIQUE.bowSeconds * (0.90 + 0.22 * 0.5 * (noise() + 1.0));
    double bowDir = 1.0;
    bool reversing = false;
    double revPhase = 0.0, revDur = 0.048;
    int bowReversalCount = 0;

    // Continuous phrase-level organic vibrato & intonation state.
    double vibPhase = 0.0;
    double vibEnv = 0.0;
    double vibRateDrift = 0.0, vibRateWalk = 0.0;
    double vibAmpDrift = 0.0, vibAmpWalk = 0.0;
    double pitchDrift = 0.0, pitchDriftWalk = 0.0;
    double attackIntonation = (p[0].midi == 55 || p[0].midi == 62 || p[0].midi == 69 || p[0].midi == 76)
        ? 0.0 : (-3.2 + 2.4 * noise());
    double bend = 0.0, cents = 0.0;

    // Continuous phrase-level trill & tremolo state (micro human jitter).
    double trillPhase = 0.0;
    int trillStep = 0;
    double trillJitter = 1.0;
    double tremPhase = 0.0;
    double tremJitter = 1.0;

    // Smoothly slewed per-note/string parameters (zero click steps across slurs!).
    Style curStyle = STYLE[p[0].art];
    const StringProfile* initProf = &VIOLIN_STRINGS[activeStr];
    double curLpHz = initProf->lpHz;
    double curSpecCut = initProf->spectralCut;
    double curStrPress = initProf->bowPressure;
    double curStrBeta = initProf->bowPosition;
    double curTorsion = initProf->torsionShare;
    double curRosin = initProf->rosin;
    double curDisp = initProf->dispersion;
    double curDecayRate = initProf->decayRate;
    double curSpeedVar = 1.0, curForceVar = 1.0, curBetaVar = 0.0, curTexVar = 1.0, curContactVar = 1.0;
    double tgtSpeedVar = 1.0, tgtForceVar = 1.0, tgtBetaVar = 0.0, tgtTexVar = 1.0, tgtContactVar = 1.0;
    double muteMix = p[0].art == SORDINO ? 1.0 : 0.0;
    double pontMix = p[0].art == PONTICELLO ? 1.0 : 0.0;
    bool slewInit = false;

    double prevSpeed = 0.0, prevForce = 0.0, prevLoop = 0.0, prevBeta = 0.12;
    bool havePrev = false;
    bool pluckedInit = false;
    double colBounceTime = 0.013;

    // Smoothing coefficients (sample-rate independent).
    const double hissCoeff = 1.0 - std::exp(-2.0 * PI * 4200.0 / sr);
    const double driftCoeff = 1.0 - std::exp(-1.0 / (sr * 0.45));
    const double driftSmoothCoeff = 1.0 - std::exp(-1.0 / (sr * 0.12));
    const double slowWalkCoeff = 1.0 - std::exp(-1.0 / (sr * 0.58));
    const double walkSmoothCoeff = 1.0 - std::exp(-1.0 / (sr * 0.16));
    const double bendCoeff = 1.0 - std::exp(-1.0 / (sr * 0.0055));
    const double exprCoeff = 1.0 - std::exp(-1.0 / (sr * 0.011));
    const double levelCoeff = 1.0 - std::exp(-1.0 / (sr * 0.048));
    const double panCoeff = 1.0 - std::exp(-1.0 / (sr * 0.011));
    const double lowCoeff = 1.0 - std::exp(-2.0 * PI * 850.0 / sr);
    const double paramSlew = 1.0 - std::exp(-1.0 / (sr * 0.016));
    const double mixSlew = 1.0 - std::exp(-1.0 / (sr * 0.018));
    const double fingerTapCoeff = 1.0 - std::exp(-2.0 * PI * 460.0 / sr);
    const double fingerDipDecay = std::exp(-1.0 / (sr * 0.012));
    const double crossCatchDecay = std::exp(-1.0 / (sr * 0.017));
    const double energyDecay = std::exp(-1.0 / (sr * 0.025));

    // Acoustic auxiliary filters.
    ViolinBandPass attackChuff(3000.0, 1.15, sr);
    ViolinBandPass rosinAir(4700.0, 0.85, sr);
    ViolinBandPass fingerWood(580.0, 1.8, sr);
    ViolinBandPass colWoodBp(2350.0, 2.5, sr);
    // Physical bridge mute: attenuates 2.2-4.5 kHz bridge hill while preserving warm hollow core.
    ViolinLowPass muteLp(1850.0, 0.72, sr);
    ViolinPeak muteBridgeNotch(2650.0, -10.5, 0.80, sr);
    ViolinPeak muteCore(680.0, 2.0, 1.10, sr);

    auto varyGesture = [&](const N& note) {
        const uint32_t seed = uint32_t(note.midi + 1) * 73856093u
                            ^ uint32_t(note.start + 1) * 19349663u
                            ^ uint32_t(note.track + 1) * 83492791u;
        Noise variation{seed};
        auto unit = [&]() { return 0.5 * (variation() + 1.0); };
        tgtSpeedVar = 0.93 + 0.14 * unit();
        tgtForceVar = 0.96 + 0.08 * unit();
        tgtBetaVar = (unit() - 0.5) * 0.007;
        tgtTexVar = 0.95 + 0.10 * unit();
        tgtContactVar = 0.91 + 0.18 * unit();
        if (!slewInit) {
            curSpeedVar = tgtSpeedVar;
            curForceVar = tgtForceVar;
            curBetaVar = tgtBetaVar;
            curTexVar = tgtTexVar;
            curContactVar = tgtContactVar;
            slewInit = true;
        }
    };
    varyGesture(p[0]);
    colBounceTime = 0.011 + 0.005 * (curContactVar - 0.91) / 0.18;

    // Only allocate bend curves for notes that supply explicit user bend data.
    std::vector<std::vector<float>> curves;
    curves.reserve(p.size());
    for (auto& n : p) {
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
        // Slurred note boundary handling (NEVER clones or stretches/retunes buffers!).
        while (i + 1 < p.size() && t >= at(p[i + 1].start)) {
            ++i;
            const int prevStr = activeStr;
            const int nextStr = chooseViolinString(p[i].midi, prevStr, true);
            const bool crossed = (nextStr != prevStr);
            const int jump = std::abs(p[i].midi - p[i - 1].midi);
            Noise vary{uint32_t(p[i].midi + 3) * 2654435761u ^ uint32_t(p[i].start + 7) * 2246822519u};
            const double vRand = 1.0 + 0.10 * vary();

            pitchFrom = pitch;
            pitchTo = p[i].midi;
            pitchTransitionStart = t;
            transitionJump = jump;
            ascendingTransition = (pitchTo > pitchFrom);

            if (crossed) {
                // Real string crossing: bow leaves old string smoothly (rings freely at its
                // own pitch!) and lands freshly on the target string.
                strRinging[prevStr] = true;
                strRingAge[prevStr] = 0.0;
                const int strGap = std::abs(nextStr - prevStr);
                const bool fastRuns = (p[i].art == RUNS);
                const double relSec = fastRuns ? 0.007 : (0.010 + 0.003 * strGap);
                const double attSec = fastRuns ? 0.008 : (0.013 + 0.005 * strGap);
                strCrossRelStep[prevStr] = 1.0 / std::max(1.0, sr * relSec);
                crossAttStep = 1.0 / std::max(1.0, sr * attSec);

                activeStr = nextStr;
                if (!strRinging[activeStr]) {
                    strings[activeStr].reset();
                    strBowWeight[activeStr] = 0.0;
                    strPrevRaw[activeStr] = 0.0;
                    strEnergy[activeStr] = 0.0;
                }
                strRinging[activeStr] = false;
                // Crossing directly sets pitch on the new string (zero phantom slide across strings!).
                pitch = pitchTo;
                pitchTransitionFrames = 0.0;
                slidingPortamento = false;
                crossCatchEnv = 1.0;
                crossCatchStrength = fastRuns ? 0.45 : (0.75 + 0.25 * std::min(2, strGap));
                havePrev = false;
            } else {
                // Same-string fingered legato or portamento on ONE continuous waveguide!
                if (cleanSlur(k[7])) {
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
            }

            // Plan organic bow reversal right on a note boundary if running short of bow hair.
            if (!reversing && p[i].art != RUNS && p[i].art != TREMOLO
                && bowStrokeAge >= 0.85 * currentBowLen) {
                reversing = true;
                revPhase = 0.0;
                revDur = 0.044;
            }

            // Reset trill state cleanly if entering a trill note.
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

        // Smoothly slew style & string profile parameters across note boundaries (click-free!).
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
        curRosin     += (prof.rosin - curRosin) * paramSlew;
        curDisp      += (prof.dispersion - curDisp) * paramSlew;
        curDecayRate += (prof.decayRate - curDecayRate) * paramSlew;
        curSpeedVar  += (tgtSpeedVar - curSpeedVar) * paramSlew;
        curForceVar  += (tgtForceVar - curForceVar) * paramSlew;
        curBetaVar   += (tgtBetaVar - curBetaVar) * paramSlew;
        curTexVar    += (tgtTexVar - curTexVar) * paramSlew;
        curContactVar += (tgtContactVar - curContactVar) * paramSlew;
        muteMix += ((n.art == SORDINO ? 1.0 : 0.0) - muteMix) * mixSlew;
        pontMix += ((n.art == PONTICELLO ? 1.0 : 0.0) - pontMix) * mixSlew;

        // Stopped string geometry for physical open-vs-stopped acoustics.
        const int stoppedSemis = std::max(0, n.midi - openMidi[activeStr]);
        const bool isOpenString = (stoppedSemis == 0);
        const double stoppedFrac = std::clamp(double(stoppedSemis) / 24.0, 0.0, 1.0);

        strings[activeStr].torsionShare = curTorsion;
        strings[activeStr].dispCoeff = std::clamp(
            curDisp * (1.0 + 0.85 * stoppedFrac * stoppedFrac), -0.095, -0.008);

        // Organic noise & bow-wander walks.
        const double white = noise();
        hiss += hissCoeff * (white - hiss);
        drift += driftCoeff * (noise() - drift);
        driftSmooth += driftSmoothCoeff * (drift - driftSmooth);
        const double bowWander = std::clamp(driftSmooth * 16.0, -0.022, 0.022);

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
        noteTechnique.pizzPoint *= (0.94 + 0.12 * (curContactVar - 0.91) / 0.18);
        noteTechnique.colLegnoPoint *= curContactVar;
        noteTechnique.pizzDecay *= curTexVar;
        noteTechnique.pluckLevel *= curForceVar;

        // Expression & dynamic level (updated before vibrato so loudness shapes vibrato!).
        while (e + 1 < expr.size() && expr[e + 1].first <= t) ++e;
        double x = expr.empty() ? 96.0 : double(expr[e].second);
        if (e + 1 < expr.size() && t > expr[e].first)
            x += (expr[e + 1].second - x) * double(t - expr[e].first) / double(expr[e + 1].first - expr[e].first);
        if (live && live->expression() >= 0) x = live->expression() * 96.0;
        express += (x / 96.0 - express) * exprCoeff;

        const double want = (n.vel / 127.0) * (0.3 + 0.7 * k[0]) * express;
        level = level < 0.0 ? want : level + (want - level) * levelCoeff;

        // Physical pitch progression: smooth finger drops/lifts, portamento slides, human trills.
        double slideSpeedNorm = 0.0;
        if (n.art == TRILL) {
            // Natural slight acceleration into the trill + micro human timing jitter.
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
            // Slightly decisive landing curve for physical finger placement.
            if (!slidingPortamento && ascendingTransition)
                eased = std::pow(eased, 0.85);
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

        // Continuous expressive vibrato (or user-provided bend curve if n.points > 0).
        const double length = dur > 0.0 ? dur : 1.0;
        if (!curves[i].empty()) {
            if ((t & 31) == 0) {
                cents = curveAt(curves[i].data(), int(curves[i].size() / 2),
                    live ? (since < 8.0 ? since : 4.0 + std::fmod(since - 4.0, 4.0)) / 8.0
                         : std::min(1.0, since / length));
            }
        } else if (!pluck) {
            const double vibRate = (4.6 + 2.3 * k[3])
                                 * (0.93 + 0.13 * std::clamp(level, 0.0, 1.0))
                                 * (1.0 + 0.07 * std::clamp(vibRateDrift * 4.5, -1.0, 1.0));
            vibPhase += 2.0 * PI * vibRate / sr;
            if (vibPhase >= 2.0 * PI) vibPhase -= 2.0 * PI;

            // Zero-mean slightly-flat wrist-vibrato waveform (+0.94 sharp / -1.06 flat).
            const double vibWave = std::sin(vibPhase) + 0.06 * std::cos(2.0 * vibPhase);
            const double vibAllowed = (n.art == STACCATO || n.art == SPICCATO || n.art == RUNS
                                    || n.art == TREMOLO || n.art == TRILL) ? 0.0 : curStyle.vib;
            const bool longEnough = live != nullptr || slurred || dur > 0.24;
            double tgtVibEnv = (vibAllowed > 0.01 && longEnough && k[2] > 0.005) ? 1.0 : 0.0;
            if (!slurred && age < 0.085) tgtVibEnv = 0.0; // clean attack pitch center
            if (fingerDipEnv > 0.1) tgtVibEnv *= (1.0 - 0.42 * fingerDipEnv);
            if (slidingPortamento) tgtVibEnv *= (1.0 - 0.72 * slideSpeedNorm);

            const double vibTau = (tgtVibEnv > vibEnv) ? (slurred ? 0.065 : 0.135) : 0.055;
            vibEnv += (tgtVibEnv - vibEnv) * (1.0 - std::exp(-1.0 / (sr * vibTau)));

            const double vibDepth = 30.0 * k[2] * vibAllowed
                                  * (0.76 + 0.34 * std::clamp(level, 0.0, 1.0))
                                  * (1.0 + 0.15 * std::clamp(vibAmpDrift * 4.5, -1.0, 1.0));
            const double driftCents = isOpenString ? 0.0 : std::clamp(pitchDrift * 14.0, -2.8, 2.8);
            const double settleCents = attackIntonation * std::exp(-age / 0.045);
            cents = vibEnv * vibDepth * vibWave + driftCents + settleCents;
        } else {
            cents = 0.0;
        }

        bend += (cents - bend) * bendCoeff;
        const double velNorm = std::clamp(n.vel / 127.0, 0.0, 1.0);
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

        // Exact physical pluck initialization once on frame 0 (NO looping step injection!).
        if (pluck && !pluckedInit) {
            pluckedInit = true;
            const double pBeta = (n.art == PIZZICATO) ? noteTechnique.pizzPoint : noteTechnique.colLegnoPoint;
            const double lpInit = (n.art == PIZZICATO)
                ? std::clamp(prof.pizzLpHz * (0.75 + 0.45 * velNorm), 2200.0, effSr * 0.40)
                : std::clamp(7800.0 * (0.85 + 0.30 * k[6]), 3800.0, effSr * 0.42);
            const double brP = std::exp(-2.0 * PI * lpInit / effSr);
            const double nutHz = isOpenString ? 24000.0 : (13500.0 - 4200.0 * stoppedFrac);
            const double nutP = std::exp(-2.0 * PI * std::min(nutHz, effSr * 0.44) / effSr);
            const double o = 2.0 * PI * f / effSr;
            const double brD = std::atan2(brP * std::sin(o), 1.0 - brP * std::cos(o)) / o;
            const double nutD = std::atan2(nutP * std::sin(o), 1.0 - nutP * std::cos(o)) / o;
            const double dD = String::allpassPhaseDelay(strings[activeStr].dispCoeff, o);
            const double initLoop = std::max(6.0, effSr / f - brD - nutD - dD);
            const double widthSec = (n.art == PIZZICATO)
                ? (0.00050 - 0.00024 * velNorm)
                : 0.00009;
            const double pluckAmp = (n.art == PIZZICATO ? 0.64 : 0.48)
                                  * std::pow(velNorm, 1.32) * noteTechnique.pluckLevel;
            strings[activeStr].initPluck(initLoop, pBeta, pluckAmp, widthSec * effSr);
            strBeta[activeStr] = pBeta;
            strLoop[activeStr] = initLoop;
        }

        // Bow envelopes & continuous phrase-level bow arm motion.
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
            const double startBurst = (!slurred && n.art != TASTO && n.art != SORDINO)
                ? (1.0 + 0.18 * std::exp(-age / 0.025)) : 1.0;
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
                // Gentle unmeasured tremolo weight: light through reversal, crisp catch after!
                strokeForce = 0.82 + 0.24 * std::fabs(tremVel);
            }
        }

        // One musical bow-phrase swell across the entire slur (not restarting every note!).
        const double swell = live ? 1.0 : phraseSwell(phraseTotalDur, age);
        const double fingerDipScale = 1.0 - (slidingPortamento ? 0.14 * slideSpeedNorm : 0.075 * fingerDipEnv);
        const double rockSpeed = 1.0 + std::clamp(0.0008 * bend, -0.018, 0.018);

        const double baseSpeedMag = (0.032 + 0.172 * level) * curSpeedVar;
        double speed = rockSpeed * baseSpeedMag * env * strokeSpeed * swell * fingerDipScale
                     * (1.0 + bowWander);

        // Dynamic bow contact point (beta): closer to bridge at ff for radiant projection.
        const double dynBetaScale = 1.12 - 0.26 * std::clamp(level, 0.0, 1.1);
        const double stopBetaScale = 1.0 + 0.12 * stoppedFrac * stoppedFrac;
        const bool fixedBeta = (tgtStyle.beta > 0.0);
        double beta = (fixedBeta ? tgtStyle.beta : (0.095 + 0.145 * k[5] + curBetaVar))
                    * curStrBeta * (fixedBeta ? 1.0 : dynBetaScale) * stopBetaScale
                    * (1.0 + std::clamp(1.6 * bowWander, -0.07, 0.07));
        if (n.art == PONTICELLO) beta = std::clamp(beta, 0.034, 0.056);
        else if (n.art == TASTO) beta = std::clamp(beta, 0.22, 0.31);
        else beta = std::clamp(beta, 0.045, 0.38);
        if (pluck) beta = (n.art == PIZZICATO) ? noteTechnique.pizzPoint : noteTechnique.colLegnoPoint;

        // Controlled Guettler attack catch & elastic spiccato bounce (NO pinned force=1.0!).
        double forceEnv = env;
        if (n.art == SPICCATO) {
            const double uSp = noteTechnique.spiccatoContact > 0.0
                ? since / noteTechnique.spiccatoContact : 1.0;
            forceEnv = (uSp >= 0.0 && uSp < 1.0)
                ? std::pow(std::sin(PI * std::min(1.0, uSp * 0.92 + 0.05)), 0.65)
                : 0.0;
        } else if (n.art != TASTO && n.art != SORDINO && !lifted) {
            const double preLoad = std::min(1.0, age / 0.011);
            forceEnv = std::max(env, 0.85 * preLoad);
        }

        double force = pluck ? 0.0
            : (FORCE_LO + 0.56 * k[4]) * curStyle.press * curStrPress
              * baseSpeedMag / (0.85 * beta)
              * forceEnv * strokeForce * curForceVar * fingerDipScale
              * (1.0 + 0.18 * crossCatchEnv * crossCatchStrength)
              * std::pow(std::min(1.0, 620.0 / f), HIGH_EASE);

        // Schelleng-safe soft ceiling prevents broken lockup whistles when k[4] is cranked.
        if (!pluck && n.art != MARCATO) {
            const double maxSafe = 1.05 * (baseSpeedMag / std::max(0.04, beta));
            if (force > maxSafe) force = maxSafe + 0.25 * (force - maxSafe);
        }

        const double grit = std::clamp((k[4] - 0.5) * 2.0, 0.0, 1.0);
        const double bite = slurred
            ? (0.28 * crossCatchEnv * crossCatchStrength)
            : ((0.55 + curStyle.accent) * std::exp(-age / 0.022));
        const double grain = hiss * (0.010 + 0.16 * grit) * std::min(curStyle.noise, 1.5) * (1.0 + 0.7 * bite);
        if (lifted) {
            const double c = std::min(1.0, env / 0.30);
            force *= c * c;
        }
        strings[activeStr].grip.v0 = std::max(0.028, (0.095 * curRosin) - 0.048 * grit);

        // Reflection lowpasses (bridge + nut/finger-flesh) with exact phase compensation!
        const double hairWidthFactor = 1.0 - 0.24 * stoppedFrac * stoppedFrac;
        const double vibDamp = 1.0 - 0.010 * std::clamp(std::fabs(bend) / 30.0, 0.0, 1.0);
        double lpHz = curLpHz * hairWidthFactor * (0.86 + 0.32 * k[6]) * (0.88 + 0.24 * level) * vibDamp;
        if (n.art == PIZZICATO) lpHz = prof.pizzLpHz * (0.76 + 0.42 * velNorm) * (0.88 + 0.24 * k[6]);
        else if (n.art == COLLEGNO) lpHz = 7800.0 * (0.85 + 0.30 * k[6]);
        else if (n.art == PONTICELLO) lpHz *= 1.28;
        else if (n.art == TASTO) lpHz *= 0.78;
        lpHz = std::clamp(lpHz, 2200.0, effSr * 0.42);
        const double brPole = std::exp(-2.0 * PI * lpHz / effSr);

        double nutHz = isOpenString ? 24000.0 : (14000.0 - 4500.0 * stoppedFrac);
        double nutGain = isOpenString ? 0.9996 : (0.9970 - 0.0025 * stoppedFrac);
        if (fingerDipEnv > 0.005) {
            nutHz *= (1.0 - 0.76 * fingerDipEnv);
            nutGain *= (1.0 - 0.055 * fingerDipEnv);
        }
        if (slidingPortamento) {
            nutHz = std::min(nutHz, 6200.0);
            nutGain *= (1.0 - 0.018 * slideSpeedNorm);
        }
        nutHz = std::clamp(nutHz, 2000.0, effSr * 0.44);
        const double nutPole = std::exp(-2.0 * PI * nutHz / effSr);

        const double o = 2.0 * PI * f / effSr;
        const double brDelay = std::atan2(brPole * std::sin(o), 1.0 - brPole * std::cos(o)) / o;
        const double nutDelay = std::atan2(nutPole * std::sin(o), 1.0 - nutPole * std::cos(o)) / o;
        const double dispDelay = String::allpassPhaseDelay(strings[activeStr].dispCoeff, o);
        const double loop = std::max(6.0, effSr / f - brDelay - nutDelay - dispDelay);

        double baseGain = std::exp(-curDecayRate / std::max(120.0, f));
        const double staccatoChoke = (n.art == STACCATO && since > noteTechnique.heldStaccato && !lifted);
        if (staccatoChoke) {
            baseGain *= 0.945;
            nutGain *= 0.965;
        }
        const double freeRing = pluckRing(n.art, f, noteTechnique);
        const double adjFreeRing = isOpenString
            ? std::min(0.9992, std::pow(freeRing, 1.0 / prof.openRingDecay))
            : freeRing;
        const double brGain = (pluck || lifted) ? adjFreeRing : baseGain;

        // Smooth string-crossing bow ramp on the newly bowed string.
        if (strBowWeight[activeStr] < 1.0)
            strBowWeight[activeStr] = std::min(1.0, strBowWeight[activeStr] + crossAttStep);
        const double effSpeed = speed * (0.55 + 0.45 * strBowWeight[activeStr]);
        const double effForce = force * strBowWeight[activeStr];

        // Woody fingerboard drop tap (same-string ascending slurs) + high-band attack rosin catch.
        const double tapDrive = fingerTapBurst * white * 0.011 * std::clamp(level, 0.25, 1.0);
        fingerTapBurst *= (1.0 - 1.0 / std::max(1.0, sr * 0.004));
        fingerTap += fingerTapCoeff * (fingerWood.run(tapDrive) - fingerTap);
        const double chuffRaw = attackChuff.run(white);
        const double chuff = pluck ? 0.0 : chuffRaw * (0.0032 * bite * std::min(1.5, effForce * 2.2) * curStyle.noise);
        const double hit = fingerTap + chuff;

        if (!havePrev) {
            prevSpeed = effSpeed; prevForce = effForce; prevLoop = loop; prevBeta = beta;
            havePrev = true;
        }

        // Update active string (2x oversampled with 4th-order Butterworth AA!).
        double y = 0.0;
        if (os == 2) {
            const double halfHit = 0.5 * hit;
            const double y0 = strings[activeStr].run(
                0.5 * (prevLoop + loop), 0.5 * (prevBeta + beta), brPole, nutPole, twCoeff, brGain, nutGain,
                0.5 * (prevSpeed + effSpeed), 0.5 * (prevForce + effForce), grain, halfHit);
            const double y1 = strings[activeStr].run(
                loop, beta, brPole, nutPole, twCoeff, brGain, nutGain,
                effSpeed, effForce, grain, halfHit);
            aa2.run(aa1.run(y0));
            y = aa2.run(aa1.run(y1));
            strPrevRaw[activeStr] = y1;
        } else {
            y = strings[activeStr].run(loop, beta, brPole, nutPole, twCoeff, brGain, nutGain,
                                       effSpeed, effForce, grain, hit);
        }

        // Save active string physical parameters so crossing away releases it seamlessly.
        strLoop[activeStr] = loop;
        strBeta[activeStr] = beta;
        strBrPole[activeStr] = brPole;
        strNutPole[activeStr] = nutPole;
        strBrGain[activeStr] = baseGain;
        strNutGain[activeStr] = nutGain;
        strRingGain[activeStr] = std::min(0.996, std::pow(baseGain, 1.8)); // natural clear ring decay
        strLastSpeed[activeStr] = effSpeed;
        strLastForce[activeStr] = effForce;
        prevSpeed = effSpeed; prevForce = effForce; prevLoop = loop; prevBeta = beta;

        // Run any previously crossed strings as they release bow force & ring freely at their own pitch!
        for (int sIdx = 0; sIdx < 4; ++sIdx) {
            if (sIdx == activeStr || !strRinging[sIdx]) continue;
            strRingAge[sIdx] += 1.0 / sr;
            if (strBowWeight[sIdx] > 0.0) {
                strBowWeight[sIdx] = std::max(0.0, strBowWeight[sIdx] - strCrossRelStep[sIdx]);
            }
            const double rf = strLastForce[sIdx] * strBowWeight[sIdx];
            const double rs = strLastSpeed[sIdx] * (0.4 + 0.6 * strBowWeight[sIdx]);
            const double rg = rf > 1e-5 ? strBrGain[sIdx] : strRingGain[sIdx];
            double rOut = 0.0;
            if (os == 2) {
                const double r0 = strings[sIdx].run(strLoop[sIdx], strBeta[sIdx], strBrPole[sIdx],
                    strNutPole[sIdx], twCoeff, rg, strNutGain[sIdx], rs, rf, 0.0, 0.0);
                const double r1 = strings[sIdx].run(strLoop[sIdx], strBeta[sIdx], strBrPole[sIdx],
                    strNutPole[sIdx], twCoeff, rg, strNutGain[sIdx], rs, rf, 0.0, 0.0);
                rOut = 0.25 * strPrevRaw[sIdx] + 0.50 * r0 + 0.25 * r1;
                strPrevRaw[sIdx] = r1;
            } else {
                rOut = strings[sIdx].run(strLoop[sIdx], strBeta[sIdx], strBrPole[sIdx],
                    strNutPole[sIdx], twCoeff, rg, strNutGain[sIdx], rs, rf, 0.0, 0.0);
            }
            y += rOut;
            strEnergy[sIdx] = std::max(std::fabs(rOut), strEnergy[sIdx] * energyDecay);
            if (strBowWeight[sIdx] <= 0.0 && strRingAge[sIdx] > 0.015 && strEnergy[sIdx] < 1e-5) {
                strRinging[sIdx] = false;
            }
        }

        // Open, radiant bridge-radiation bandwidth (sparkling bowed sheen past 10 kHz).
        double cut = (8400.0 + 2800.0 * stoppedFrac + 2600.0 * k[6] * (0.25 + 0.75 * level))
                   * curSpecCut * curStyle.bright;
        if (n.art == PIZZICATO) cut *= 0.90;
        else if (n.art == COLLEGNO) cut *= 1.15;
        cut = std::clamp(cut, 2000.0, std::min(18000.0, sr * 0.45));
        const double c = std::exp(-2.0 * PI * cut / sr);
        tone = (1.0 - c) * y + c * tone;
        low += lowCoeff * (tone - low);

        // Smooth crossfade for sul ponticello glare & con sordino physical bridge mute.
        const double pontTone = 1.25 * (tone - 0.52 * low);
        y = tone + pontMix * (pontTone - tone);
        const double mutedTone = 1.38 * muteCore.run(muteBridgeNotch.run(muteLp.run(y)));
        y += muteMix * (mutedTone - y);

        // Crisp pizzicato finger-release pad snap / col legno wooden battuto double-bounce clack!
        if (n.art == PIZZICATO && since < 0.005) {
            y += fingerWood.run(white) * 0.045 * velNorm * std::exp(-since / 0.0014);
        } else if (n.art == COLLEGNO) {
            const double woodHit1 = since < 0.006 ? std::exp(-since / 0.0013) : 0.0;
            const double dt2 = since - colBounceTime;
            const double woodHit2 = (dt2 >= 0.0 && dt2 < 0.006) ? 0.36 * std::exp(-dt2 / 0.0012) : 0.0;
            y += colWoodBp.run(white) * 0.24 * velNorm * (woodHit1 + woodHit2);
        }

        // Crisp high-band rosin slip texture (tightly gated by slipping and contact pressure).
        if (!pluck) {
            const double slipTexture = strings[activeStr].grip.slipping ? 1.0 : 0.18;
            const double proxGain = std::clamp(0.13 / beta, 0.58, 1.90);
            const double rosinNoise = rosinAir.run(white);
            y += rosinNoise * std::sqrt(std::max(0.0, std::fabs(effSpeed) * effForce))
               * (0.0038 + 0.018 * grit * grit) * (0.68 + 1.05 * bite)
               * curStyle.noise * slipTexture * proxGain * curTexVar;
            y += chuff * 0.45;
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