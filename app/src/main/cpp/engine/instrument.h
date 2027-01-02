// WSPO Instrument Engine (WIE): what the renderer and the live engine need from any instrument.
#pragma once
#include <memory>
#include "../instruments/violin.h"
namespace wspo {
// Receives a played voice's dry stereo samples and supplies its live controls.
struct Sink {
    virtual ~Sink() = default;
    virtual int push(float l, float r) = 0;              // 0 hold, 1 released, 2 stop
    virtual double expression() const { return -1; }     // below 0 = not being played live
};
struct Resonator { virtual ~Resonator() = default; virtual void process(std::vector<float>& stereo) = 0; };
struct Instrument {
    virtual ~Instrument() = default;
    virtual std::unique_ptr<Resonator> resonator(int sr) const = 0;   // the instrument's body
    virtual void render(std::vector<float>& bus, int sr, const std::vector<N>& line, int bpm, const Params& k,
                        const int* curve, int curveCount,
                        std::vector<float>* trace = nullptr) const = 0;  // offline; trace = pitch only
    virtual void perform(int sr, const std::vector<N>& line, const Params& k, Sink& out) const = 0;   // live
};
struct Violin : Instrument {
    struct Wood : Resonator {
        Body body;
        explicit Wood(int sr) : body(sr) {}
        void process(std::vector<float>& m) override { body.process(m); }
    };
    std::unique_ptr<Resonator> resonator(int sr) const override { return std::make_unique<Wood>(sr); }
    void render(std::vector<float>& bus, int sr, const std::vector<N>& line, int bpm, const Params& k,
                const int* curve, int curveCount, std::vector<float>* trace) const override {
        phrase(bus, sr, line, bpm, k, curve, curveCount, static_cast<Offline*>(nullptr), trace);
    }
    void perform(int sr, const std::vector<N>& line, const Params& k, Sink& out) const override {
        std::vector<float> none;
        phrase(none, sr, line, 120, k, nullptr, 0, &out);
    }
};
// Registry. A new instrument adds its class and an entry here.
inline const Instrument& instrument(int = 0) { static const Violin violin; return violin; }
}
