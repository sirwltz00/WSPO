// Live playing through Oboe. Each held key synthesises on its own thread a few milliseconds ahead;
// the audio callback mixes the dry voices into one body and room.
#pragma once
#include <oboe/Oboe.h>
#include <sys/resource.h>
#include <array>
#include <atomic>
#include <chrono>
#include <mutex>
#include <thread>
#include "renderer.h"
namespace wspo {
constexpr int RATE = 48000;
struct Voice : Sink {
    static constexpr unsigned SIZE = 4096, AHEAD = 1024;   // floats; AHEAD = 512 frames, about 11 ms
    float ring[SIZE] = {}, k[10] = {};
    std::atomic<unsigned> head{0}, tail{0};
    std::atomic<bool> busy{false}, done{false}, released{false}, quit{false};
    std::atomic<float> finger{-1};
    const std::atomic<float>* knobs = nullptr;
    unsigned count = 0;
    std::atomic<unsigned> age{0};
    std::thread worker;
    int push(float l, float r) override {
        if ((count++ & 127) == 0) for (int i = 0; i < 10; ++i) k[i] = knobs[i].load();   // rack moves are heard
        unsigned h = head.load();
        while (h - tail.load() >= AHEAD) {
            if (quit) return 2;
            std::this_thread::sleep_for(std::chrono::microseconds(700));
        }
        ring[h % SIZE] = l; ring[(h + 1) % SIZE] = r; head.store(h + 2);
        return quit ? 2 : released ? 1 : 0;
    }
    double expression() const override { return finger.load(); }
    void end() { quit = true; if (worker.joinable()) worker.join(); busy = false; }
};
class Engine : public oboe::AudioStreamDataCallback, public oboe::AudioStreamErrorCallback {
    std::array<Voice, 8> voices;
    std::array<std::atomic<float>, 10> knobs{};
    std::shared_ptr<oboe::AudioStream> stream;
    std::unique_ptr<Resonator> body;
    std::unique_ptr<acoustics::Reverb> rooms[3];
    std::vector<float> mix;
    std::mutex lock;        // UI calls and stream restarts only, never the audio callback
    unsigned notes = 0;
    bool open() {
        oboe::AudioStreamBuilder b;
        b.setFormat(oboe::AudioFormat::Float)->setChannelCount(2)->setSampleRate(RATE)
         ->setSampleRateConversionQuality(oboe::SampleRateConversionQuality::Medium)
         ->setPerformanceMode(oboe::PerformanceMode::LowLatency)->setSharingMode(oboe::SharingMode::Exclusive)
         ->setUsage(oboe::Usage::Media)->setDataCallback(this)->setErrorCallback(this);
        if (b.openStream(stream) != oboe::Result::OK) { stream.reset(); return false; }
        if (stream->requestStart() != oboe::Result::OK) { stream->close(); stream.reset(); return false; }
        return true;
    }
public:
    void controls(const float* k) { for (int i = 0; i < 10; ++i) knobs[i] = k[i]; }
    int noteOn(int midi, int vel, int art, const float* k) {
        std::lock_guard<std::mutex> guard(lock);
        controls(k);
        if (!stream) {
            body = instrument().resonator(RATE);
            for (int i = 0; i < 3; ++i) rooms[i] = std::make_unique<acoustics::Reverb>(RATE, i, k[8]);
            mix.reserve(1 << 15);
            if (!open()) return -1;
        }
        Voice* v = nullptr;
        for (auto& c : voices) if (!c.busy) { v = &c; break; }
        if (!v) for (auto& c : voices)      // all in use: take a released one, else the oldest
            if (!v || c.released > v->released || (c.released == v->released && c.age < v->age)) v = &c;
        v->end();
        v->tail = v->head.load(); v->count = 0;   // never rewind: the callback may be reading
        v->age = ++notes;
        v->done = false; v->released = false; v->quit = false; v->finger = -1; v->knobs = knobs.data();
        v->busy = true;
        v->worker = std::thread([=] {
            setpriority(PRIO_PROCESS, 0, -16);
            for (int i = 0; i < 10; ++i) v->k[i] = knobs[i].load();
            std::vector<N> line = {{midi, 0, 1 << 22, vel, art, 64, 0}};
            resolve(line, 120);
            instrument().perform(RATE, line, v->k, *v);
            v->done = true;
        });
        return int(v - voices.data());
    }
    void noteOff(int id) { if (id >= 0 && id < 8) voices[id].released = true; }
    void expression(int id, float x) { if (id >= 0 && id < 8) voices[id].finger = x; }
    void stop() {
        std::lock_guard<std::mutex> guard(lock);
        if (stream) { stream->stop(); stream->close(); stream.reset(); }
        for (auto& v : voices) v.end();
    }
    oboe::DataCallbackResult onAudioReady(oboe::AudioStream*, void* data, int32_t frames) override {
#ifdef __aarch64__   // flush denormals, or decaying resonators can stall the audio thread
        uint64_t fpcr;
        asm volatile("mrs %0, fpcr" : "=r"(fpcr));
        asm volatile("msr fpcr, %0" : : "r"(fpcr | (1u << 24)));
#endif
        mix.assign(size_t(frames) * 2, 0.f);
        for (auto& v : voices) {
            if (!v.busy) continue;
            bool finished = v.done;
            unsigned note = v.age;
            unsigned t = v.tail.load(), n = std::min<unsigned>(v.head.load() - t, unsigned(frames) * 2);
            for (unsigned i = 0; i < n; ++i) mix[i] += v.ring[(t + i) % Voice::SIZE];
            v.tail.store(t + n);
            if (finished && v.head.load() == t + n && v.age == note) v.busy = false;
        }
        body->process(mix);
        rooms[std::clamp(int(knobs[9].load()), 0, 2)]->process(mix);
        limit(mix);
        std::copy(mix.begin(), mix.end(), static_cast<float*>(data));
        return oboe::DataCallbackResult::Continue;
    }
    void onErrorAfterClose(oboe::AudioStream*, oboe::Result) override {   // e.g. headphones unplugged
        std::lock_guard<std::mutex> guard(lock);
        if (stream) { stream.reset(); open(); }
    }
};
}
