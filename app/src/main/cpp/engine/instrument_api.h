// Stable interface implemented by every synthesizable instrument.
#pragma once
#include "note.h"
#include <memory>
#include <vector>

namespace wspo {
// Receives a played voice's dry stereo samples and supplies its live controls.
struct Sink {
    virtual ~Sink() = default;
    virtual int push(float l, float r) = 0;          // 0 hold, 1 released, 2 stop
    virtual double expression() const { return -1; } // below 0 = not being played live
};

struct Resonator {
    virtual ~Resonator() = default;
    virtual void process(std::vector<float>& stereo) = 0;
};

struct Instrument {
    virtual ~Instrument() = default;
    virtual std::unique_ptr<Resonator> resonator(int sr) const = 0;
    virtual void render(std::vector<float>& bus, int sr, const std::vector<N>& line, int bpm,
                        const Params& k, const int* curve, int curveCount,
                        std::vector<float>* trace = nullptr) const = 0;
    virtual void perform(int sr, const std::vector<N>& line, const Params& k, Sink& out) const = 0;
    virtual std::vector<float> autoBend(int midi, int start, int len, int art, int bpm,
                                        float depth, float rate) const = 0;
};

struct InstrumentDescriptor {
    const char* id;
    const char* name;
    const char* category;
    int low;
    int high;
    const Instrument* (*get)();
};
}
