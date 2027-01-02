// The synthesis engine: plays instrument voices into the shared room, offline or block by block.
#pragma once
#include "instrument.h"
#include "../reverb.h"
namespace wspo {
// Output path of a held key: blocks go through body and room to the sink (0 hold, 1 released, 2 stop).
struct Live : Sink {
    Body body; acoustics::Reverb room; std::function<int(std::vector<float>&)> sink;
    std::vector<float> block; int state = 0;
    Live(int sr, int space, float amount, std::function<int(std::vector<float>&)> out)
        : body(sr), room(sr, space, amount), sink(std::move(out)) {}
    int push(float l, float r) override {
        block.push_back(l); block.push_back(r);
        if (block.size() == 2048) { body.process(block); room.process(block); limit(block); state = sink(block); block.clear(); }
        return state;
    }
};
// Synthesises a held key block by block for as long as the sink keeps asking.
inline void hold(int midi, int vel, int art, int sr, const Params& k, std::function<int(std::vector<float>&)> sink) {
    std::vector<N> n = {{midi, 0, 1 << 22, vel, art, 64, 0}};
    resolve(n, 120);
    Live live(sr, int(k.space), k.reverbAmount, std::move(sink));
    instrument().perform(sr, n, k, live);
}

inline std::vector<N> readNotes(const int* d, int count, const float* bends) {
    std::vector<N> notes;
    for (int i = 0; i + 8 < count; i += 9) {
        N note{d[i], d[i+1], d[i+2], d[i+3], d[i+4], d[i+5], d[i+6]};
        note.portamento = d[i+7];
        note.effect = d[i+8];
        notes.push_back(note);
        if (bends) { int c = int(*bends++); notes.back().bend = bends; notes.back().points = c; bends += 2 * c; }
    }
    return notes;
}
// Played pitch as (seconds, midi) pairs every 10 ms; a NaN pair ends each slurred line.
inline std::vector<float> pitchTrace(const int* d, int count, int bpm, const Params& k, const float* bends) {
    std::vector<N> notes = readNotes(d, count, bends);
    std::vector<float> out, none;
    for (auto& p : group(notes, bpm)) {
        instrument().render(none, 48000, p, bpm, k, nullptr, 0, &out);
        out.push_back(NAN); out.push_back(NAN);
    }
    return out;
}

// data: {midi, startStep, lengthSteps, velocity, articulation, pan, track, portamentoPreset, effect}*
// k: dynamics, expression, pressure, position, brightness, reverb amount, room
inline std::vector<uint8_t> renderWav(const int* d, int count, int bpm, int sr, const Params& k,
                                      const float* bends = nullptr, const int* curve = nullptr, int curveCount = 0) {
    std::vector<N> notes = readNotes(d, count, bends);
    std::vector<std::vector<N>> phrases = group(notes, bpm);
    int end = 0;
    for (auto& n : notes) end = std::max(end, n.start + n.len);
    int space = int(k.space);
    size_t frames = size_t((long long)end * sr * 15 / bpm) + size_t(sr * (acoustics::space(space).rt60 * 0.8 + 0.7));
    std::vector<float> mix(frames * 2, 0.f);
    for (auto& p : phrases) instrument().render(mix, sr, p, bpm, k, curve, curveCount);
    instrument().resonator(sr)->process(mix);
    acoustics::reverb(mix, sr, space, k.reverbAmount);
    limit(mix);
    uint32_t data = uint32_t(frames * 4);
    std::vector<uint8_t> w(44 + data);
    auto str = [&](int o, const char* s) { std::memcpy(&w[o], s, 4); };
    auto le = [&](size_t o, uint32_t v, int bytes) { for (int i = 0; i < bytes; ++i) w[o + i] = (v >> (8 * i)) & 255; };
    str(0, "RIFF"); le(4, 36 + data, 4); str(8, "WAVE"); str(12, "fmt "); le(16, 16, 4);
    le(20, 1, 2); le(22, 2, 2); le(24, sr, 4); le(28, sr * 4, 4); le(32, 4, 2); le(34, 16, 2);
    str(36, "data"); le(40, data, 4);
    for (size_t i = 0; i < mix.size(); ++i) {
        float x = std::isfinite(mix[i]) ? std::clamp(mix[i], -1.f, 1.f) : 0.f;
        le(44 + i * 2, uint16_t(int16_t(x * 32767)), 2);
    }
    return w;
}
}
