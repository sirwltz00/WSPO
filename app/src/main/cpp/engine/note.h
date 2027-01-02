// One performed note, shared by articulations, instruments and the renderer.
#pragma once
#include <cstddef>
namespace wspo {
// Player and room controls. from() is the one place that knows the order Kotlin sends them in.
struct Params {
    // Vibrato depth/speed remain internal defaults; the effect is selected per note.
    float dynamics = .7f, expression = 1, vibratoDepth = .4f, vibratoSpeed = .5f, bowPressure = .5f,
          bowPosition = .5f, brightness = .6f, reverbAmount = .25f;
    int space = 0;
    static constexpr int COUNT = 7; // dynamics, expression, pressure, position, brightness, reverb, room
    Params() = default;
    Params(const float (&v)[COUNT]) { *this = from(v, COUNT); }
    static Params from(const float* v, size_t n) {
        Params p;
        float* f[] = {&p.dynamics, &p.expression, &p.bowPressure, &p.bowPosition, &p.brightness, &p.reverbAmount};
        for (size_t i = 0; i < 6 && i < n; ++i) *f[i] = v[i];
        if (n > 6) p.space = int(v[6]);
        return p;
    }
};
enum NoteEffect { EFFECT_NONE = 0, EFFECT_VIBRATO = 1, EFFECT_TREMOLO = 2 };
// porta: -1 = context-aware Auto, 0 = Slow, 1 = Medium, 2 = Fast.
struct N { int midi, start, len, vel, art, pan, track; const float* bend = nullptr; int points = 0; int id = 0;
          int portamento = -1, effect = EFFECT_NONE;
          int vib = 0; }; // vibrato shape: 7 bits each of start, peak, end (% of note), depth (50 = normal)
}
