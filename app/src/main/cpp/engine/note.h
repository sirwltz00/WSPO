// One performed note, shared by articulations, instruments and the renderer.
#pragma once
#include <cstddef>
namespace wspo {
// Player and room controls. from() is the one place that knows the order Kotlin sends them in.
struct Params {
    float dynamics = .7f, expression = 1, vibratoDepth = .4f, vibratoSpeed = .5f, bowPressure = .5f,
          bowPosition = .5f, brightness = .6f, portamento = 0, reverbAmount = .25f;
    int space = 0;
    static constexpr int COUNT = 10;
    Params() = default;
    Params(const float (&v)[COUNT]) { *this = from(v, COUNT); }
    static Params from(const float* v, size_t n) {
        Params p;
        float* f[] = {&p.dynamics, &p.expression, &p.vibratoDepth, &p.vibratoSpeed, &p.bowPressure,
                      &p.bowPosition, &p.brightness, &p.portamento, &p.reverbAmount};
        for (size_t i = 0; i < 9 && i < n; ++i) *f[i] = v[i];
        if (n > 9) p.space = int(v[9]);
        return p;
    }
};
struct N { int midi, start, len, vel, art, pan, track; const float* bend = nullptr; int points = 0; int id = 0; };
}
