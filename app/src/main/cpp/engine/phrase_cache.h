// Keeps each phrase's dry audio, so only phrases whose inputs changed are synthesised again.
#pragma once
#include "instrument.h"
#include <map>
#include <mutex>
#include <string>
namespace wspo {
struct PhraseCache {
    struct Entry { size_t first = 0; std::vector<float> audio; unsigned used = 0; bool ready = false; };
    static constexpr size_t LIMIT = 16u << 20; // floats, 64 MB
    std::map<std::string, Entry> entries;
    std::mutex lock;
    size_t size = 0; unsigned pass = 0; int misses = 0;

    template <class Phrase>
    void add(std::vector<float>& stem, std::vector<float>& scratch, int engine, int sr, Phrase& phrase,
             int bpm, const Params& k, const int* curve, int curveCount) {
        std::string key;
        auto put = [&](const auto& v) { key.append(reinterpret_cast<const char*>(&v), sizeof v); };
        put(engine); put(sr); put(bpm);
        for (float v : {k.dynamics, k.expression, k.vibratoDepth, k.vibratoSpeed, k.bowPressure,
                        k.bowPosition, k.brightness}) put(v);
        int from = phrase[0].start, to = 0;
        put(phrase.size());
        for (const N& n : phrase) {
            for (int v : {n.midi, n.start, n.len, n.vel, n.art, n.pan, n.track, n.points,
                          n.portamento, n.effect, n.vib}) put(v);
            if (n.points > 0) key.append(reinterpret_cast<const char*>(n.bend), n.points * 2 * sizeof(float));
            from = std::min(from, n.start); to = std::max(to, n.start + n.len);
        }
        // Window: 1 s before the phrase to 6 s after it. Only the expression points it can reach.
        const int lo = std::max(0, from - bpm / 15 - 1), hi = to + bpm * 2 / 5 + 1;
        int first = -1, before = -1, after = -1;
        std::vector<int> inside, near;
        auto take = [&](std::vector<int>& v, int c) { if (c >= 0) v.insert(v.end(), curve + c, curve + c + 3); };
        for (int c = 0; c + 2 < curveCount; c += 3) {
            if (curve[c] != phrase[0].track) continue;
            if (first < 0) first = c;
            if (curve[c + 1] < lo) before = c;
            else if (curve[c + 1] <= hi) take(inside, c);
            else if (after < 0) after = c;
        }
        if (first >= 0 && first != before && curve[first + 1] < lo) take(near, first);
        take(near, before);
        near.insert(near.end(), inside.begin(), inside.end());
        take(near, after);
        for (int v : near) put(v);

        Entry& e = entries[key];
        e.used = pass;
        bool cut = false;
        if (!e.ready) {
            ++misses;
            instrument(engine).render(scratch, sr, phrase, bpm, k, near.data(), int(near.size()));
            auto at = [&](int step) { return std::min(scratch.size(), size_t((long long)step * sr * 15 / bpm) * 2); };
            size_t a = at(lo), b = at(hi);
            const size_t begin = a, end = b;
            while (a < b && scratch[a] == 0.f) ++a;
            while (b > a && scratch[b - 1] == 0.f) --b;
            e.first = a; e.audio.assign(scratch.begin() + a, scratch.begin() + b); e.ready = true;
            std::fill(scratch.begin() + begin, scratch.begin() + end, 0.f);
            size += e.audio.size();
            cut = b == scratch.size(); // tail clipped by the song end: don't reuse it
        }
        for (size_t i = 0; i < e.audio.size() && e.first + i < stem.size(); ++i) stem[e.first + i] += e.audio[i];
        if (cut) { size -= e.audio.size(); entries.erase(key); }
    }
    void trim() {
        for (auto it = entries.begin(); size > LIMIT && it != entries.end();)
            if (it->second.used != pass) { size -= it->second.audio.size(); it = entries.erase(it); } else ++it;
    }
};
inline PhraseCache& phraseCache() { static PhraseCache cache; return cache; }
}
