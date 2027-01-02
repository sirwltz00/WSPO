// BOWED STRINGS: articulation family for violin, viola, cello and double bass.
// Owns HOW a bowed string is played: articulation list, Smart choice, slurs, bow gestures and intonation.
// An instrument supplies WHAT it sounds like: its Style table (one row per articulation) and its Technique
// values, so the same technique differs between instruments (a cello spiccato is slower and heavier).
// Implemented: sustain, legato, vibrato, staccato, spiccato, detache, marcato, pizzicato, con sordino,
// tremolo, trills, runs, col legno, sul ponticello, sul tasto, Smart.
// Planned: grace notes, harmonics, portato, double stops.
#pragma once
#include "../engine/dsp.h"
#include "../engine/note.h"

namespace wspo {
enum Art { SUSTAIN, LEGATO, VIBRATO, STACCATO, SPICCATO, DETACHE, MARCATO, PIZZICATO,
           SORDINO, TREMOLO, TRILL, RUNS, COLLEGNO, PONTICELLO, TASTO, SMART };

// att/rel seconds, hold = bowed share of the note, beta = bow position (0 = player setting).
struct Style { double att, rel, hold, accent, vib, beta, press, bright, noise, ring; };

// Values every bowed instrument must set for itself.
struct Technique {
    double spiccatoContact, heldStaccato, tremoloHz, trillHz, pizzPoint, colLegnoPoint, pluckLevel, pizzDecay, lowestHz, bowSeconds;
};

inline bool isPlucked(int art) { return art == PIZZICATO || art == COLLEGNO; }
inline bool isDetachedStop(int art) { return art == STACCATO || art == SPICCATO || isPlucked(art); }
inline bool crossesString(int semitones, float portamento) { return semitones > 5 && portamento < 0.7f; }

inline double smootherStep(double x) {
    x = std::clamp(x, 0.0, 1.0);
    return x * x * x * (x * (x * 6.0 - 15.0) + 10.0);
}

inline double trillOffset(int art, double since, const Technique& t) {
    if (art != TRILL) return 0.0;
    // Gentle ease-in speed with smooth finger alternation rather than a rigid square wave.
    const double warm = std::clamp(0.78 + std::max(0.0, since) / 0.28, 0.78, 1.0);
    const double phase = std::fmod(std::max(0.0, since) * t.trillHz * warm, 1.0);
    constexpr double edge = 0.055;
    auto ease = [](double x) {
        x = std::clamp(x, 0.0, 1.0);
        return x * x * (3.0 - 2.0 * x);
    };
    if (phase < 0.52 - edge) return 0.0;
    if (phase < 0.52 + edge) return 2.0 * ease((phase - (0.52 - edge)) / (2.0 * edge));
    if (phase < 1.0 - edge) return 2.0;
    return 2.0 * (1.0 - ease((phase - (1.0 - edge)) / (2.0 * edge)));
}

// Below this Portamento setting a slur is a fingered legato change; above it the finger slides.
inline bool cleanSlur(float portamento) { return portamento < 0.025f; }

// Realistic same-string finger drop/lift duration (even with Portamento = 0, a real finger
// moves across 8-28 ms rather than teleporting in 0 ms!).
inline double fingerTransitionTime(int semitones, bool ascending, bool runs, double variation = 1.0) {
    const int gap = std::abs(semitones);
    double base = 0.011;
    if (runs) {
        base = ascending ? 0.0085 : 0.0072;
        if (gap >= 3) base += 0.0020;
    } else if (gap <= 2) {
        base = ascending ? 0.0125 : 0.0100;
    } else if (gap <= 5) {
        base = ascending ? 0.0175 : 0.0145;
    } else {
        base = 0.021 + 0.0018 * std::min(gap - 5, 7);
    }
    return base * std::clamp(variation, 0.90, 1.12);
}

// Portamento slide time (when Portamento >= 0.025) or short finger hand-off otherwise.
inline double legatoTransitionTime(int semitones, float portamento, double variation = 1.0) {
    const double amount = std::clamp(double(portamento), 0.0, 1.0);
    if (amount < 0.025) return fingerTransitionTime(semitones, semitones > 0, false, variation);
    const double interval = std::clamp(std::abs(semitones) / 7.0, 0.55, 1.55);
    const double base = 0.022 + 0.21 * std::pow(amount, 1.40) * interval;
    return base * std::clamp(variation, 0.90, 1.10);
}

inline double bowStopTime(int art, const Style& s, double dur, bool held, bool released, double releasedAt,
                          const Technique& t) {
    return art == SPICCATO ? t.spiccatoContact
         : art == STACCATO ? t.heldStaccato + 0.045  // smooth stop, brief resting choke
         : !held ? dur * s.hold
         : released ? releasedAt
         : 1e9;
}

inline double bowEnvelope(int art, const Style& s, double attack, int vel, double age, double since,
                          double stopAt, bool lifted, const Technique& t) {
    const double attTime = std::max(0.002, attack * (1.0 + std::max(0.0, (75.0 - vel) / 40.0)));
    const double u = std::min(1.0, age / attTime);
    // Bowed strings speak briskly; gentle S-curve onset reserved for sul tasto & con sordino.
    double env = (art == TASTO || art == SORDINO)
        ? u * u * (3.0 - 2.0 * u)
        : std::pow(u, 0.68);
    if (lifted) {
        const double r = std::max(0.0, 1.0 - (since - stopAt) / std::max(0.005, s.rel));
        env *= r * r * (3.0 - 2.0 * r);
    }
    if (art == SPICCATO) {
        const double c = std::max(0.015, t.spiccatoContact);
        env = since < c ? std::pow(std::sin(PI * std::clamp(since / c, 0.0, 1.0)), 0.78) : 0.0;
    }
    return env;
}

// Right-arm gesture per stroke: speed (negative = opposite bow direction) and weight.
struct Stroke { double speed, force; };
inline Stroke bowStroke(int art, double since, double dur, const Technique& t) {
    const double u = dur > 0 ? std::min(1.0, since / dur) : 1.0;
    auto burst = [&](double tau) { return std::exp(-since / tau); };
    switch (art) {
        case DETACHE:
            return {1.0 + 0.42 * burst(0.048) - 0.24 * u * u,
                    1.0 + 0.34 * burst(0.024)};
        case MARCATO:
            // Controlled heroic martele bite without blowing past the Schelleng scratch limit.
            return {1.0 + 0.78 * burst(0.055) - 0.24 * u,
                    1.0 + 0.88 * burst(0.019)};
        case STACCATO: {
            // Smooth 16 ms cosine deceleration into a heavy resting stop (zero 1-sample click!).
            double sp = 0.0;
            if (since < t.heldStaccato) {
                sp = 1.0 + 0.82 * burst(0.024);
            } else if (since < t.heldStaccato + 0.016) {
                const double x = (since - t.heldStaccato) / 0.016;
                sp = (1.0 + 0.82 * std::exp(-t.heldStaccato / 0.024)) * 0.5 * (1.0 + std::cos(PI * x));
            }
            return {sp, 0.92 + 0.75 * burst(0.014)};
        }
        case SPICCATO:
            return {1.42, 0.64};
        case RUNS:
            // Steady agile bow; articulation comes from crisp left-hand finger stops, not right-arm jabs.
            return {1.04 + 0.06 * burst(0.016),
                    0.98 + 0.08 * burst(0.012)};
        case TASTO:
            return {1.34, 0.58};
        case PONTICELLO:
            return {1.08, 0.74};
        case SORDINO:
            return {0.92, 0.84};
        case TREMOLO:
            return {1.0, 0.86};
        case TRILL:
            return {1.04, 0.96};
        default: break;
    }
    // Long notes: raised-cosine bow reversal with a gentle fresh-stroke rosin catch.
    const int bow = int(since / t.bowSeconds);
    const double into = since - bow * t.bowSeconds;
    const double outTurn = std::min(1.0, (t.bowSeconds - into) / 0.036);
    const double inTurn = bow > 0 ? std::min(1.0, into / 0.032) : 1.0;
    const double ease = [](double x) { return 0.5 - 0.5 * std::cos(PI * std::clamp(x, 0.0, 1.0)); }(
        std::min(outTurn, inTurn));
    const double strokeBurst = bow > 0 ? 0.16 * std::exp(-into / 0.030) : 0.20 * burst(0.028);
    return {(bow & 1 ? -ease : ease), 1.0 + strokeBurst};
}

inline double accentShape(const Style& s, double since) { return 1.0 + s.accent * std::exp(-since / 0.045); }

inline double phraseSwell(double dur, double since) {
    return dur > 0.65 ? 1.0 + 0.075 * std::sin(PI * std::clamp(since / dur, 0.0, 1.0)) : 1.0;
}

inline double fingerChange(bool slurred, double since) {
    const double change = (since - 0.012) / 0.022;
    return slurred ? 1.0 - 0.055 * std::exp(-change * change) : 1.0;
}

inline double bowReversal(int art, double since, const Technique& t) {
    if (art != TREMOLO) return 1.0;
    const double phase = 2.0 * PI * t.tremoloHz * since + 0.4;
    return std::sin(phase) * (0.92 + 0.08 * std::sin(2.0 * phase + 0.5));
}

inline double pluckExcitation(int art, int vel, double sample, double period, double& soft, const Technique& t) {
    if (sample >= period) return 0.0;
    const double point = art == PIZZICATO ? t.pizzPoint : t.colLegnoPoint;
    soft += ((sample < point * period ? 1.0 - point : -point) - soft)
          * (art == PIZZICATO ? 0.2 + 0.3 * vel / 127.0 : 0.7);
    return soft * t.pluckLevel * vel / 127.0;
}

inline double pluckRing(int art, double f, const Technique& t) {
    const double scale = (art == COLLEGNO) ? 0.32 : 1.0;
    const double decay = std::clamp(t.pizzDecay * std::pow(t.lowestHz / std::max(40.0, f), 0.58),
                                    0.28, t.pizzDecay) * scale;
    return std::pow(10.0, -3.0 / (std::max(40.0, f) * decay));
}

// Smart picks articulation from length, velocity, tempo and neighbour connectivity.
inline void resolve(std::vector<N>& v, int bpm) {
    const std::vector<N> src = v;
    for (auto& n : v) {
        if (n.art < 0 || n.art > SMART) n.art = SMART;
        if (n.art != SMART) continue;
        bool before = false, after = false;
        for (auto& o : src) if (o.track == n.track) {
            if (o.start < n.start && o.start + o.len >= n.start) before = true;
            if (o.start > n.start && o.start <= n.start + n.len) after = true;
        }
        if (n.len <= 1 && (before || after)) n.art = bpm >= 90 ? RUNS : DETACHE;
        else if (n.len <= 2 && !after) n.art = n.vel >= 105 ? SPICCATO : STACCATO;
        else if (n.vel >= 112) n.art = MARCATO;
        else if (before) n.art = LEGATO;
        else n.art = n.len >= 8 ? VIBRATO : DETACHE;
    }
}

// Deterministic smooth player intonation curve (fallback & UI visualization).
// Uses oversampled cosine points with realistic slightly-flat violin vibrato rocking
// (note: phrase() runs an even richer continuous oscillator when n.points == 0).
inline std::vector<float> autoBend(const Style* styles, int midi, int start, int len, int art, int bpm, float depth, float rate) {
    if (art == PIZZICATO || art == COLLEGNO) return {0.f, 0.f, 1.f, 0.f};
    const double secs = std::max(0.05, len * 15.0 / bpm);
    Noise r{uint32_t(midi * 1009 + start * 7919 + 17)};
    r(); r();
    const bool slur = (art == LEGATO || art == RUNS);
    const double styleVib = (art >= 0 && art < SMART) ? styles[art].vib : 0.6;
    const double amp = 30.0 * depth * styleVib;
    const double freq = 4.6 + 2.3 * rate;
    const bool vib = amp > 0.5 && (slur || secs > 0.24);
    const int steps = std::clamp(int(secs * 48.0), 8, 256);

    std::vector<float> p;
    p.reserve(size_t(steps + 2) * 2);
    double drift = 0.0, phase = 0.0;
    const double dt = secs / steps;
    for (int s = 0; s <= steps; ++s) {
        const double at = s * dt;
        const double norm = std::clamp(at / secs, 0.0, 1.0);
        drift = 0.92 * drift + 0.35 * r();
        const double grow = slur
            ? std::clamp(0.55 + at / 0.16, 0.0, 1.0)
            : std::clamp((at - 0.085) / 0.24, 0.0, 1.0);
        const double vibWave = std::sin(phase) + 0.06 * std::cos(2.0 * phase);
        const double settle = slur ? 0.0 : (-3.0 + 2.0 * r()) * std::exp(-at / 0.045);
        const double cents = drift + settle + (vib ? amp * grow * vibWave : 0.0);
        p.push_back(float(norm));
        p.push_back(float(cents));
        phase += 2.0 * PI * freq * (1.0 + 0.03 * r()) * dt;
    }
    return p;
}

// Sorts, resolves Smart and chains slurred notes (never slurs out of staccato/spiccato/plucked!).
inline std::vector<std::vector<N>> group(std::vector<N>& notes, int bpm) {
    std::stable_sort(notes.begin(), notes.end(), [](const N& a, const N& b) { return a.start < b.start; });
    resolve(notes, bpm);
    std::vector<std::vector<N>> phrases;
    for (auto& n : notes) {
        bool joined = false;
        const bool slur = (n.art == LEGATO || n.art == RUNS);
        const bool overlapSlur = (n.art == SUSTAIN || n.art == VIBRATO);
        if (slur || overlapSlur) for (auto& p : phrases) {
            N& l = p.back();
            if (l.track == n.track && l.start < n.start
                && l.start + l.len >= n.start + (slur ? 0 : 1)
                && !isDetachedStop(l.art)) {
                l.len = n.start - l.start;
                p.push_back(n);
                joined = true;
                break;
            }
        }
        if (!joined) phrases.push_back({n});
    }
    return phrases;
}

// For each note, the index of the note it is slurred from, or -1.
inline std::vector<int> slurs(const int* d, int count, int bpm) {
    std::vector<N> notes;
    for (int i = 0; i + 6 < count; i += 7) {
        notes.push_back({d[i], d[i+1], d[i+2], d[i+3], d[i+4], d[i+5], d[i+6]});
        notes.back().id = i / 7;
    }
    const size_t n = notes.size();
    std::vector<int> out(2 * n, -1); // slur sources, then resolved articulations
    for (auto& p : group(notes, bpm))
        for (size_t i = 1; i < p.size(); ++i) out[p[i].id] = p[i - 1].id;
    for (auto& m : notes) out[n + m.id] = m.art;
    return out;
}
}