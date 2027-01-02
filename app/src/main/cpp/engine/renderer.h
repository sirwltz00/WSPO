// The synthesis engine: routes notes to their instrument voices, then mixes them into the shared room.
#pragma once
#include "instrument.h"
#include "phrase_cache.h"
#include "../reverb.h"

namespace wspo {
// Output path of a held key: blocks go through the instrument body and room to the sink.
struct Live : Sink {
    std::unique_ptr<Resonator> body;
    acoustics::Reverb room;
    std::function<int(std::vector<float>&)> sink;
    std::vector<float> block;
    int state = 0;
    Live(int sr, int space, float amount, int engineIndex, std::function<int(std::vector<float>&)> out)
        : body(instrument(engineIndex).resonator(sr)), room(sr, space, amount), sink(std::move(out)) {}
    int push(float l, float r) override {
        block.push_back(l); block.push_back(r);
        if (block.size() == 2048) {
            body->process(block); room.process(block); limit(block);
            state = sink(block); block.clear();
        }
        return state;
    }
};

inline int engineForTrack(int track, const int* trackEngines, int trackCount) {
    if (trackEngines && track >= 0 && track < trackCount) return trackEngines[track];
    return trackEngines ? -1 : defaultInstrumentIndex();
}

inline void hold(int midi, int vel, int art, int sr, const Params& k,
                 std::function<int(std::vector<float>&)> sink,
                 int engineIndex = -1) {
    if (engineIndex < 0) engineIndex = defaultInstrumentIndex();
    if (instrumentDescriptor(engineIndex) == nullptr) return;
    std::vector<N> n = {{midi, 0, 1 << 22, vel, art, 64, 0}};
    resolve(n, 120);
    Live live(sr, int(k.space), k.reverbAmount, engineIndex, std::move(sink));
    instrument(engineIndex).perform(sr, n, k, live);
}

inline std::vector<N> readNotes(const int* d, int count, const float* bends) {
    std::vector<N> notes;
    if (!d || count <= 0) return notes;
    for (int i = 0; i + 8 < count; i += 9) {
        N note{d[i], d[i+1], d[i+2], d[i+3], d[i+4], d[i+5], d[i+6]};
        note.portamento = d[i+7];
        note.effect = d[i+8] & 3;
        note.vib = d[i+8] >> 2;
        notes.push_back(note);
        if (bends) {
            const int c = std::clamp(int(*bends++), 0, 4096);
            notes.back().bend = bends;
            notes.back().points = c;
            bends += 2 * c;
        }
    }
    return notes;
}

// Played pitch as (seconds, midi) pairs every 10 ms; a NaN pair ends each slurred line.
// trackEngines maps each Kotlin track index to a generated native instrument index.
inline std::vector<float> pitchTrace(const int* d, int count, int bpm, const Params& k,
                                     const float* bends, const int* trackEngines = nullptr,
                                     int trackCount = 0) {
    std::vector<N> notes = readNotes(d, count, bends);
    std::vector<float> out, none;
    for (int engineIndex = 0; engineIndex < instrumentCount(); ++engineIndex) {
        std::vector<N> selected;
        for (const auto& note : notes)
            if (engineForTrack(note.track, trackEngines, trackCount) == engineIndex)
                selected.push_back(note);
        if (selected.empty()) continue;
        for (auto& phrase : group(selected, bpm)) {
            instrument(engineIndex).render(none, 48000, phrase, bpm, k, nullptr, 0, &out);
            out.push_back(NAN); out.push_back(NAN);
        }
    }
    return out;
}

// data: {midi, startStep, lengthSteps, velocity, articulation, pan, track, portamentoPreset, effect}*
// k: dynamics, expression, pressure, position, brightness, reverb amount, room
// trackEngines: one generated native instrument index per project track (-1 means unavailable).
inline std::vector<uint8_t> renderWav(const int* d, int count, int bpm, int sr, const Params& k,
                                      const float* bends = nullptr, const int* curve = nullptr,
                                      int curveCount = 0, const int* trackEngines = nullptr,
                                      int trackCount = 0, const float* trackKnobs = nullptr, int trackKnobCount = 0) {
    std::vector<N> notes = readNotes(d, count, bends);
    std::vector<N> supported;
    int end = 0;
    for (const auto& note : notes) {
        const int engineIndex = engineForTrack(note.track, trackEngines, trackCount);
        if (engineIndex < 0 || instrumentDescriptor(engineIndex) == nullptr) continue;
        supported.push_back(note);
        end = std::max(end, note.start + note.len);
    }

    const int space = int(k.space);
    const size_t frames = size_t((long long)end * sr * 15 / bpm)
        + size_t(sr * (acoustics::space(space).rt60 * 0.8 + 0.7));
    std::vector<float> mix(frames * 2, 0.f);

    PhraseCache& cache = phraseCache();
    std::lock_guard<std::mutex> guard(cache.lock);
    ++cache.pass;
    std::vector<float> scratch(frames * 2, 0.f);

    // Each instrument gets its own dry bus and body resonator. Only the room is shared.
    for (int engineIndex = 0; engineIndex < instrumentCount(); ++engineIndex) {
        std::vector<N> line;
        for (const auto& note : supported)
            if (engineForTrack(note.track, trackEngines, trackCount) == engineIndex)
                line.push_back(note);
        if (line.empty()) continue;

        std::vector<float> stem(frames * 2, 0.f);
        for (auto& phrase : group(line, bpm))
            {
            const int t = phrase[0].track;
            const bool own = trackKnobs && t >= 0 && (t + 1) * Params::COUNT <= trackKnobCount;
            cache.add(stem, scratch, engineIndex, sr, phrase, bpm,
                      own ? Params::from(trackKnobs + t * Params::COUNT, Params::COUNT) : k, curve, curveCount);
        }
        instrument(engineIndex).resonator(sr)->process(stem);
        for (size_t i = 0; i < mix.size(); ++i) mix[i] += stem[i];
    }

    cache.trim();

    acoustics::reverb(mix, sr, space, k.reverbAmount);
    limit(mix);
    const uint32_t data = uint32_t(frames * 4);
    std::vector<uint8_t> w(44 + data);
    auto str = [&](int o, const char* s) { std::memcpy(&w[o], s, 4); };
    auto le = [&](size_t o, uint32_t v, int bytes) {
        for (int i = 0; i < bytes; ++i) w[o + i] = (v >> (8 * i)) & 255;
    };
    str(0, "RIFF"); le(4, 36 + data, 4); str(8, "WAVE"); str(12, "fmt "); le(16, 16, 4);
    le(20, 1, 2); le(22, 2, 2); le(24, sr, 4); le(28, sr * 4, 4); le(32, 4, 2); le(34, 16, 2);
    str(36, "data"); le(40, data, 4);
    for (size_t i = 0; i < mix.size(); ++i) {
        const float x = std::isfinite(mix[i]) ? std::clamp(mix[i], -1.f, 1.f) : 0.f;
        le(44 + i * 2, uint16_t(int16_t(x * 32767)), 2);
    }
    return w;
}
}
