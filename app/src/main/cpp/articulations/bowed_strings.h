// BOWED STRINGS: articulation family for violin, viola, cello and double bass.
// Owns HOW a bowed string is played: articulation list, Smart choice, slurs, bow gestures and intonation.
// An instrument supplies WHAT it sounds like: its Style table (one row per articulation) and its Technique
// values, so the same technique differs between instruments (a cello spiccato is slower and heavier).
// User-facing articulations: sustain, legato, staccato, spiccato, detache, marcato, pizzicato,
// con sordino, trills, runs, col legno, sul ponticello, sul tasto and Smart. Vibrato/Tremolo
// enum slots remain reserved to preserve the instrument Style-table layout; the effects themselves
// are selected per note and layered over an articulation.
// Planned: grace notes, harmonics, portato, double stops.
#pragma once
#include "../engine/dsp.h"
#include "../engine/note.h"
namespace wspo {
enum Art { SUSTAIN, LEGATO, VIBRATO, STACCATO, SPICCATO, DETACHE, MARCATO, PIZZICATO,
           SORDINO, TREMOLO, TRILL, RUNS, COLLEGNO, PONTICELLO, TASTO, SMART }; // VIBRATO/TREMOLO are reserved style slots
constexpr int ART_COUNT = SMART + 1;   // Smart is resolved before any per-articulation table is read
// att/rel seconds, hold = bowed share of the note, beta = bow position (0 = player setting).
struct Style { double att, rel, hold, accent, vib, beta, press, bright, noise, ring; };
// Values every bowed instrument must set for itself.
struct Technique {
    double spiccatoContact, heldStaccato, tremoloHz, trillHz, pizzPoint, colLegnoPoint, pluckLevel, pizzDecay, lowestHz, bowSeconds;
};
inline bool isPlucked(int art) { return art == PIZZICATO || art == COLLEGNO; }
inline bool crossesString(int semitones, float portamento) { return semitones > 5 && portamento < 0.7f; }
inline double smootherStep(double x) {
    x = std::clamp(x, 0.0, 1.0);
    return x * x * x * (x * (x * 6.0 - 15.0) + 10.0);
}
inline double trillOffset(int art, double since, const Technique& t) {
    if (art != TRILL) return 0.0;
    const double phase = std::fmod(std::max(0.0, since) * t.trillHz, 1.0);
    constexpr double edge = 0.042;
    if (phase < 0.5 - edge) return 0.0;
    if (phase < 0.5 + edge) return 2.0 * smootherStep((phase - (0.5 - edge)) / (2.0 * edge));
    if (phase < 1.0 - edge) return 2.0;
    return 2.0 * (1.0 - smootherStep((phase - (1.0 - edge)) / (2.0 * edge)));
}
// Legato is a connected bow gesture. The note-level Auto/Slow/Medium/Fast choice
// supplies a glide amount; variation lets repeated transitions breathe naturally
// without sounding mechanically identical.
inline double legatoTransitionTime(int semitones, float portamento, double variation = 1.0) {
    const double amount = std::clamp(double(portamento), 0.0, 1.0);
    if (amount < 0.025) return 0.003;
    const double interval = std::clamp(std::abs(semitones) / 7.0, 0.55, 1.45);
    const double base = 0.018 + 0.19 * std::pow(amount, 1.45) * interval;
    return base * std::clamp(variation, 0.82, 1.18);
}
// Auto scales the glide from the destination note's duration and pitch distance.
// Runs use a crisp, fast finger glide (audible string shift without smearing).
// Explicit Slow/Medium/Fast presets always override Auto.
inline float portamentoAmount(const N& from, const N& to, int bpm) {
    if (to.portamento == 0) return 0.65f; // Slow
    if (to.portamento == 1) return 0.45f; // Medium
    if (to.portamento == 2) return 0.25f; // Fast
    const int jump = std::abs(to.midi - from.midi);
    if (to.art == RUNS) {
        return jump >= 3 ? float(std::clamp(0.24 + 0.015 * (jump - 3), 0.24, 0.34)) : 0.18f;
    }
    const double seconds = std::max(0, to.len) * 15.0 / std::max(40, bpm);
    const double duration = std::clamp((seconds - 0.55) / 0.85, 0.0, 1.0);
    double amount = 0.25 + 0.25 * duration;
    if (jump >= 7) amount = std::clamp(0.35 + 0.005 * (jump - 7), 0.35, 0.40);
    return float(amount);
}
inline double staccatoActiveTime(double dur, const Technique& t) {
    if (dur <= 0.02) return t.heldStaccato;
    const double stretched = t.heldStaccato + 0.18 * std::max(0.0, dur - t.heldStaccato);
    return std::min(dur * 0.70, std::min(stretched, t.heldStaccato * 1.75));
}
inline double bowStopTime(int art, const Style& s, double dur, bool held, bool released, double releasedAt,
                          const Technique& t) {
    return art == SPICCATO ? t.spiccatoContact
           : art == STACCATO ? staccatoActiveTime(dur, t) + 0.014
           : !held ? dur * s.hold : released ? releasedAt : 1e9;
}
inline double bowEnvelope(int art, const Style& s, double attack, int vel, double age, double since,
                          double stopAt, bool lifted, const Technique& t) {
    if (art == SPICCATO) {
        if (since >= t.spiccatoContact) return 0.0;
        const double u = std::clamp(since / std::max(0.01, t.spiccatoContact), 0.0, 1.0);
        return std::pow(std::max(0.0, std::sin(PI * u)), 0.65) * (1.16 - 0.34 * u);
    }
    double env = std::min(1.0, age / (attack * (1 + std::max(0.0, (75.0 - vel) / 25))));
    env = env * env * (3 - 2 * env);
    if (lifted) {
        const double r = std::clamp((since - stopAt) / std::max(0.008, s.rel), 0.0, 1.0);
        env *= 1.0 - r * r * (3.0 - 2.0 * r);
    }
    return env;
}
// Below this Portamento setting a slur is a clean finger change; above it the finger slides.
inline bool cleanSlur(float portamento) { return portamento < 0.025f; }
// What the right arm does during each stroke: bow speed (negative = the other direction) and weight.
struct Stroke { double speed, force; };
inline Stroke bowStroke(int art, double since, double dur, const Technique& t) {
    const double u = dur > 0 ? std::min(1.0, since / dur) : 1.0;
    auto burst = [&](double tau) { return std::exp(-since / tau); };
    switch (art) {
        case DETACHE:    return {(1.0 + 0.38 * burst(0.06)) * (1.0 - 0.42 * u * u), 1.0 + 0.32 * burst(0.025) - 0.12 * u * u};
        case MARCATO:    return {1.0 + 0.85 * burst(0.07) - 0.28 * u, 1.0 + 0.85 * burst(0.020) - 0.18 * u};
        case STACCATO: {
            const double active = staccatoActiveTime(dur, t);
            const double decelStart = std::max(0.016, active - 0.028);
            double spdStop = 1.0;
            if (since >= active) spdStop = 0.0;
            else if (since > decelStart) {
                const double d = (since - decelStart) / (active - decelStart);
                spdStop = 1.0 - d * d * (3.0 - 2.0 * d);
            }
            const double frcTail = since > decelStart
                ? 1.0 - 0.45 * std::clamp((since - decelStart) / std::max(0.012, active + 0.014 - decelStart), 0.0, 1.0)
                : 1.0;
            return {(1.0 + 0.80 * burst(0.032)) * spdStop, (1.0 + 1.05 * burst(0.018)) * frcTail};
        }
        case SPICCATO: {
            const double su = std::clamp(since / std::max(0.01, t.spiccatoContact), 0.0, 1.0);
            return {1.15 + 0.45 * std::sin(PI * su), 0.92 + 0.52 * burst(0.014) - 0.30 * su};
        }
        case RUNS:       return {1.0 + 0.12 * burst(0.025), 1.0 + 0.16 * burst(0.014)};
        case TASTO:      return {1.35, 0.55};                                      // airy flautando
        case PONTICELLO: return {1.22, 0.58};                                      // fast light bow near bridge for glassy partials
        case SORDINO:    return {0.9, 0.85};
        case TREMOLO: {
            const double ph = 2.0 * PI * t.tremoloHz * since + 0.4;
            return {1.0, 0.78 + 0.40 * std::fabs(std::sin(ph))};
        }
        case TRILL:      return {1.05, 0.96 + 0.06 * std::sin(2.0 * PI * t.trillHz * since)};
        default: break;
    }
    // Long notes: the bow runs out and turns smoothly with gentle weight relief across reversals.
    const int bow = int(since / t.bowSeconds);
    const double into = since - bow * t.bowSeconds;
    double turn = std::min(1.0, (t.bowSeconds - into) / 0.045);
    if (bow > 0) turn = std::min(turn, into / 0.045);
    turn = smootherStep(turn);
    return {(bow & 1 ? -turn : turn), (0.82 + 0.18 * turn) * (1.0 + 0.25 * burst(0.05))};
}
inline double accentShape(const Style& s, double since) { return 1 + s.accent * std::exp(-since / 0.045); }
inline double phraseSwell(double dur, double since) {
    return dur > 0.6 ? 1 + 0.18 * std::sin(PI * std::min(1.0, since / dur)) : 1;
}
inline double fingerChange(bool slurred, double since) {
    // Crisp left-hand finger transfer notch at note boundary so rapid runs articulate cleanly.
    const double change = (since - 0.005) / 0.014;
    return slurred ? 1.0 - 0.085 * std::exp(-change * change) : 1.0;
}
inline double fingerChangeHuman(bool slurred, double since, double center, double width, double depth) {
    if (!slurred) return 1.0;
    const double change = (since - center) / std::max(0.004, width);
    return 1.0 - depth * std::exp(-change * change);
}
inline double bowReversal(int art, double since, const Technique& t) {   // tremolo
    if (art != TREMOLO) return 1.0;
    const double phase = 2.0 * PI * t.tremoloHz * since + 0.4;
    const double brisk = std::tanh(1.85 * std::sin(phase)) / 0.9517;
    return brisk * (0.92 + 0.08 * std::sin(2.0 * phase + 0.6));
}
inline double pluckExcitation(int art, int vel, double sample, double period, double& soft, const Technique& t) {
    if (sample >= period) return 0;
    double point = art == PIZZICATO ? t.pizzPoint : t.colLegnoPoint;   // a released displacement, not noise
    soft += ((sample < point * period ? 1 - point : -point) - soft) * (art == PIZZICATO ? 0.2 + 0.3 * vel / 127.0 : 0.7);
    return soft * t.pluckLevel * vel / 127.0;
}
inline double pluckRing(int art, double f, const Technique& t) {
    double decay = std::clamp(t.pizzDecay * std::sqrt(t.lowestHz / f), 0.35, t.pizzDecay) * (art == COLLEGNO ? 0.4 : 1.0);
    return std::pow(10.0, -3.0 / (f * decay));
}
// Smart picks from length, velocity, tempo and whether neighbours connect.
inline void resolve(std::vector<N>& v, int bpm) {
    const std::vector<N> src = v;
    for (auto& n : v) {
        if (n.art < 0 || n.art > SMART) n.art = SMART;   // unassigned notes are Smart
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
        else n.art = n.len >= 8 ? SUSTAIN : DETACHE;
    }
}

// Deterministic "player" intonation as (position 0..1, cents) points: approach, drift and vibrato.
inline std::vector<float> autoBend(const Style* styles, int midi, int start, int len, int art, int bpm,
                                   float depth, float rate, double baseVibHz = 4.4, int shape = 0) {
    const double from = (shape & 127) / 100.0, top = ((shape >> 7) & 127) / 100.0,
        until = ((shape >> 14) & 127) / 100.0, amount = ((shape >> 21) & 127) / 50.0;
    auto envelope = [&](double u) {
        if (u <= from || u >= until) return 0.0;
        const double x = std::clamp(u < top ? (u - from) / std::max(1e-3, top - from)
                                            : (until - u) / std::max(1e-3, until - top), 0.0, 1.0);
        return amount * x * x * (3 - 2 * x);
    };
    if (art == PIZZICATO || art == COLLEGNO) return {0, 0, 1, 0};
    double secs = len * 15.0 / bpm, sec = 0.17, sign = 1, drift = 0;
    Noise r{uint32_t(midi * 1009 + start * 7919 + 17)}; r(); r();
    const bool slur = art == LEGATO || art == RUNS;
    const float initCents = art == RUNS ? float(1.5 * r())
                          : art == LEGATO ? float(3.2 * r())
                          : float(-9.0 + 5.0 * r());
    std::vector<float> p = {0.f, initCents};
    if (slur) sec = 0.065 + 0.025 * (0.5 * (r() + 1.0));   // the vibrating hand carries over a slur organically
    auto add = [&](double at, double cents) {
        double t = at / secs;
        if (t > p[p.size() - 2] + 0.005 && t < 0.97) { p.push_back(float(t)); p.push_back(float(cents)); }
    };
    add(0.085, 2.8 * r());
    double amp = 55 * depth * (art >= 0 && art < SMART ? styles[art].vib : 0.6);
    bool vib = amp > 0.5 && secs > 0.35;
    while (sec < secs - 0.05) {
        drift = 0.7 * drift + 2.5 * r();
        double grow = slur ? std::clamp(0.35 + sec / 0.28, 0.0, 1.0) : std::clamp((sec - 0.12) / 0.45, 0.0, 1.0);
        add(sec, drift + (vib ? amp * (shape ? envelope(sec / secs) : grow) * (sign * (1 + 0.15 * r()) - 0.12) : 0));
        sec += vib ? 0.5 / (baseVibHz + 2.4 * rate) * (1 + 0.08 * r()) : 0.22;
        sign = -sign;
    }
    p.push_back(1.f); p.push_back(float(drift * 0.5));
    return p;
}
// Sorts, resolves Smart and chains slurred notes.
inline std::vector<std::vector<N>> group(std::vector<N>& notes, int bpm) {
    std::stable_sort(notes.begin(), notes.end(), [](const N& a, const N& b) { return a.start < b.start; });
    resolve(notes, bpm);
    std::vector<std::vector<N>> phrases;
    for (auto& n : notes) {
        bool joined = false;
        bool slur = n.art == LEGATO || n.art == RUNS, overlapSlur = n.art == SUSTAIN || n.art == VIBRATO;
        if (slur || overlapSlur) for (auto& p : phrases) {
            N& l = p.back();
            if (l.track == n.track && l.start < n.start && l.start + l.len >= n.start + (slur ? 0 : 1)
                && l.art != PIZZICATO && l.art != COLLEGNO) {
                l.len = n.start - l.start; p.push_back(n); joined = true; break;
            }
        }
        if (!joined) phrases.push_back({n});
    }
    return phrases;
}
// For each note, the index of the note it is slurred from, or -1.
inline std::vector<int> slurs(const int* d, int count, int bpm) {
    std::vector<N> notes;
    for (int i = 0; i + 8 < count; i += 9) {
        N note{d[i], d[i+1], d[i+2], d[i+3], d[i+4], d[i+5], d[i+6]};
        note.portamento = d[i+7];
        note.effect = d[i+8];
        note.id = i / 9;
        notes.push_back(note);
    }
    size_t n = notes.size();
    std::vector<int> out(2 * n, -1);   // slur sources, then resolved articulations
    for (auto& p : group(notes, bpm)) for (size_t i = 1; i < p.size(); ++i) out[p[i].id] = p[i - 1].id;
    for (auto& m : notes) out[n + m.id] = m.art;
    return out;
}
}