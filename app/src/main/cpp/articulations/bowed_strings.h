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
inline bool crossesString(int semitones, float portamento) { return semitones > 5 && portamento < 0.7f; }
inline double trillOffset(int art, double since, const Technique& t) {
    if (art != TRILL) return 0.0;
    // Alternate the upper note with short eased finger changes instead of a hard
    // square-wave semitone jump. This keeps trills articulated without sounding gated.
    const double phase = std::fmod(std::max(0.0, since) * t.trillHz, 1.0);
    constexpr double edge = 0.035;
    auto ease = [](double x) {
        x = std::clamp(x, 0.0, 1.0);
        return x * x * (3.0 - 2.0 * x);
    };
    if (phase < 0.5 - edge) return 0.0;
    if (phase < 0.5 + edge) return 2.0 * ease((phase - (0.5 - edge)) / (2.0 * edge));
    if (phase < 1.0 - edge) return 2.0;
    return 2.0 * (1.0 - ease((phase - (1.0 - edge)) / (2.0 * edge)));
}
// Legato is a connected bow gesture, not an automatic glissando. With the Portamento
// control at zero, only a tiny 3 ms pitch hand-off is used to avoid a discontinuity.
// Raising the control adds an eased finger slide. variation is deliberately bounded
// to +/-10% so repeated transitions are related but not mechanically identical.
inline double legatoTransitionTime(int semitones, float portamento, double variation = 1.0) {
    const double amount = std::clamp(double(portamento), 0.0, 1.0);
    if (amount < 0.025) return 0.003;
    const double interval = std::clamp(std::abs(semitones) / 7.0, 0.55, 1.45);
    const double base = 0.018 + 0.19 * std::pow(amount, 1.45) * interval;
    return base * std::clamp(variation, 0.90, 1.10);
}
inline double smootherStep(double x) {
    x = std::clamp(x, 0.0, 1.0);
    return x * x * x * (x * (x * 6.0 - 15.0) + 10.0);
}
inline double bowStopTime(int art, const Style& s, double dur, bool held, bool released, double releasedAt,
                          const Technique& t) {
    return art == SPICCATO ? t.spiccatoContact : art == STACCATO ? t.heldStaccato + 0.05   // bow stays, then lifts
           : !held ? dur * s.hold : released ? releasedAt : 1e9;
}
inline double bowEnvelope(int art, const Style& s, double attack, int vel, double age, double since,
                          double stopAt, bool lifted, const Technique& t) {
    const double attTime = std::max(0.002, attack * (1.0 + std::max(0.0, (75.0 - vel) / 38.0)));
    const double u = std::min(1.0, age / attTime);
    // A bowed string catches briskly rather than swelling in like a wind breath.
    // Keep soft S-curve onset only for gentle flautando (sul tasto) and muted passages.
    double env = (art == TASTO || art == SORDINO)
        ? u * u * (3.0 - 2.0 * u)
        : std::pow(u, 0.72);
    if (lifted) {
        const double r = std::max(0.0, 1.0 - (since - stopAt) / std::max(0.005, s.rel));
        env *= r * r * (3.0 - 2.0 * r);
    }
    if (art == SPICCATO)
        env = since < t.spiccatoContact ? std::sin(PI * since / t.spiccatoContact) : 0.0;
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
        case DETACHE:    return {1 + 0.50 * burst(0.055) - 0.30 * u * u, 1 + 0.42 * burst(0.026)};
        case MARCATO:    return {1 + 1.05 * burst(0.065) - 0.28 * u, 1 + 1.55 * burst(0.020)};
        case STACCATO:   return {since < t.heldStaccato ? 1 + 0.95 * burst(0.028) : 0.0, 1 + 1.45 * burst(0.014)};
        case SPICCATO:   return {1.45, 0.68};
        case RUNS:       return {1 + 0.28 * burst(0.025), 1 + 0.40 * burst(0.014)};
        case TASTO:      return {1.35, 0.55};
        case PONTICELLO: return {1.0, 0.78};
        case SORDINO:    return {0.9, 0.85};
        case TREMOLO:    return {1.0, 1 + 0.5 * std::fabs(std::cos(2 * PI * t.tremoloHz * since + 0.4))};
        case TRILL:      return {1.05, 1.0};
        default: break;
    }
    // Long notes: crisp bow-direction reversals with a brief re-bite on each new stroke.
    const int bow = int(since / t.bowSeconds);
    const double into = since - bow * t.bowSeconds;
    const double outTurn = std::min(1.0, (t.bowSeconds - into) / 0.032);
    const double inTurn = bow > 0 ? std::min(1.0, into / 0.028) : 1.0;
    const double turn = std::min(outTurn, inTurn);
    const double strokeBurst = bow > 0 ? std::exp(-into / 0.035) : burst(0.032);
    return {(bow & 1 ? -turn : turn), 1.0 + 0.34 * strokeBurst};
}
inline double accentShape(const Style& s, double since) { return 1 + s.accent * std::exp(-since / 0.045); }
inline double phraseSwell(double dur, double since) {
    // Gentle bow-phrase arc rather than a big symmetrical woodwind breath swell.
    return dur > 0.7 ? 1.0 + 0.085 * std::sin(PI * std::min(1.0, since / dur)) : 1.0;
}
inline double fingerChange(bool slurred, double since) {
    // A small transfer of left-hand pressure, not a note retrigger or a large
    // amplitude hole. The bow remains engaged through the whole slur.
    const double change = (since - 0.020) / 0.034;
    return slurred ? 1.0 - 0.065 * std::exp(-change * change) : 1.0;
}
inline double bowReversal(int art, double since, const Technique& t) {   // tremolo
    if (art != TREMOLO) return 1.0;
    const double phase = 2.0 * PI * t.tremoloHz * since + 0.4;
    // Smooth velocity reversal with a slight asymmetry between the two bow strokes.
    return std::sin(phase) * (0.90 + 0.10 * std::sin(2.0 * phase + 0.6));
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
        else n.art = n.len >= 8 ? VIBRATO : DETACHE;
    }
}

// Deterministic "player" intonation as (position 0..1, cents) points: approach, drift and vibrato.
inline std::vector<float> autoBend(const Style* styles, int midi, int start, int len, int art, int bpm, float depth, float rate) {
    if (art == PIZZICATO || art == COLLEGNO) return {0, 0, 1, 0};
    double secs = len * 15.0 / bpm, sec = 0.16, sign = 1, drift = 0;
    Noise r{uint32_t(midi * 1009 + start * 7919 + 17)}; r(); r();
    const bool slur = art == LEGATO || art == RUNS;
    std::vector<float> p = {0.f, slur ? 0.f : float(-4.5 + 3.0 * r())};
    if (slur) sec = 0.065;   // the vibrating hand carries over a slur
    auto add = [&](double at, double cents) {
        double t = at / secs;
        if (t > p[p.size() - 2] + 0.005 && t < 0.97) { p.push_back(float(t)); p.push_back(float(cents)); }
    };
    add(0.065, 1.8 * r());
    // Realistic solo-violin vibrato width (roughly +/-15 to +/-30 cents at typical settings).
    double amp = 32.0 * depth * (art >= 0 && art < SMART ? styles[art].vib : 0.6);
    bool vib = amp > 0.5 && secs > 0.30;
    while (sec < secs - 0.05) {
        drift = 0.7 * drift + 1.8 * r();
        double grow = slur ? std::clamp(0.45 + sec / 0.24, 0.0, 1.0) : std::clamp((sec - 0.10) / 0.38, 0.0, 1.0);
        add(sec, drift + (vib ? amp * grow * (sign * (1.0 + 0.14 * r()) - 0.08) : 0.0));
        sec += vib ? 0.5 / (4.8 + 2.2 * rate) * (1.0 + 0.07 * r()) : 0.22;
        sign = -sign;
    }
    p.push_back(1.f); p.push_back(float(drift * 0.4));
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
    for (int i = 0; i + 6 < count; i += 7) {
        notes.push_back({d[i], d[i+1], d[i+2], d[i+3], d[i+4], d[i+5], d[i+6]});
        notes.back().id = i / 7;
    }
    size_t n = notes.size();
    std::vector<int> out(2 * n, -1);   // slur sources, then resolved articulations
    for (auto& p : group(notes, bpm)) for (size_t i = 1; i < p.size(); ++i) out[p[i].id] = p[i - 1].id;
    for (auto& m : notes) out[n + m.id] = m.art;
    return out;
}
}