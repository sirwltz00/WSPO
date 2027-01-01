// One performed note, shared by articulations, instruments and the renderer.
#pragma once
namespace wspo {
struct N { int midi, start, len, vel, art, pan, track; const float* bend = nullptr; int points = 0; int id = 0; };
}
