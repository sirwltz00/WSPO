// Live playing through Oboe. Each held key synthesises on its own thread a few milliseconds ahead;
// the audio callback mixes the dry voices into one body and room.
#pragma once
#include <oboe/Oboe.h>
#include <sys/resource.h>
#include <array>
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <mutex>
#include <thread>
#include "renderer.h"
namespace wspo {
constexpr int RATE = 48000;
// A pooled voice: one long-lived worker thread feeding a single-producer single-consumer ring.
struct Voice : Sink {
    static constexpr unsigned SIZE = 4096, AHEAD = 1024;   // floats; AHEAD = 512 frames, about 11 ms
    float ring[SIZE] = {};
    std::atomic<unsigned> head{0}, tail{0}, wanted{0};
    std::atomic<bool> sounding{false}, released{false};
    std::atomic<float> finger{-1};
    const std::atomic<float>* knobs = nullptr;
    Params params;
    unsigned playing = 0, count = 0;
    int midi = 69, vel = 90, art = 0;
    bool quit = false;
    std::mutex m; std::condition_variable wake; std::thread worker;
    void refresh() { float k[Params::COUNT]; for (int i = 0; i < Params::COUNT; ++i) k[i] = knobs[i].load(); params = k; }
    int push(float l, float r) override {
        if ((count++ & 127) == 0) refresh();   // rack moves are heard while the note sounds
        unsigned h = head.load(std::memory_order_relaxed);
        while (h - tail.load(std::memory_order_acquire) >= AHEAD) {
            if (wanted.load() != playing) return 2;
            std::this_thread::sleep_for(std::chrono::microseconds(700));
        }
        ring[h % SIZE] = l; ring[(h + 1) % SIZE] = r;
        head.store(h + 2, std::memory_order_release);
        return wanted.load() != playing ? 2 : released ? 1 : 0;
    }
    double expression() const override { return finger.load(); }
    void run() {
        setpriority(PRIO_PROCESS, 0, -16);
        for (;;) {
            std::vector<N> line;
            {
                std::unique_lock<std::mutex> g(m);
                wake.wait(g, [&] { return quit || (sounding && wanted.load() != playing); });
                if (quit) return;
                playing = wanted.load(); count = 0;
                line = {{midi, 0, 1 << 22, vel, art, 64, 0}};
            }
            refresh();
            resolve(line, 120);
            instrument().perform(RATE, line, params, *this);
            std::lock_guard<std::mutex> g(m);
            if (wanted.load() == playing) sounding = false;
        }
    }
    void start(int note, int velocity, int articulation) {   // never waits for the previous note
        { std::lock_guard<std::mutex> g(m); midi = note; vel = velocity; art = articulation;
          released = false; finger = -1; sounding = true; ++wanted; }
        wake.notify_one();
    }
    void cancel() { std::lock_guard<std::mutex> g(m); sounding = false; ++wanted; }
    ~Voice() override {
        { std::lock_guard<std::mutex> g(m); quit = true; ++wanted; }
        wake.notify_one();
        if (worker.joinable()) worker.join();
    }
};
class Engine : public oboe::AudioStreamDataCallback, public oboe::AudioStreamErrorCallback {
    std::array<Voice, 8> voices;
    std::array<std::atomic<float>, Params::COUNT> knobs{};
    std::shared_ptr<oboe::AudioStream> stream;
    std::unique_ptr<Resonator> body;
    std::unique_ptr<acoustics::Reverb> rooms[3];
    std::vector<float> mix;
    std::mutex lock;        // UI calls and stream restarts only, never the audio callback
    unsigned notes = 0, age[8] = {};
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
    void controls(const float* k) { for (int i = 0; i < Params::COUNT; ++i) knobs[i] = k[i]; }
    int noteOn(int midi, int vel, int art, const float (&k)[Params::COUNT]) {
        std::lock_guard<std::mutex> guard(lock);
        controls(k);
        if (!stream) {
            body = instrument().resonator(RATE);
            for (int i = 0; i < 3; ++i) rooms[i] = std::make_unique<acoustics::Reverb>(RATE, i, Params(k).reverbAmount);
            mix.reserve(1 << 15);
            if (!open()) return -1;
        }
        int pick = -1;
        for (int i = 0; i < 8; ++i) if (!voices[i].sounding) { pick = i; break; }
        if (pick < 0) for (int i = 0; i < 8; ++i)      // all in use: take a released one, else the oldest
            if (pick < 0 || voices[i].released > voices[pick].released
                || (voices[i].released == voices[pick].released && age[i] < age[pick])) pick = i;
        Voice& v = voices[pick];
        age[pick] = ++notes;
        if (!v.worker.joinable()) {   // set once, before the thread exists
            v.knobs = knobs.data();
            v.worker = std::thread([&v] { v.run(); });
        }
        v.start(midi, vel, art);
        return pick;
    }
    void noteOff(int id) { if (id >= 0 && id < 8) voices[id].released = true; }
    void expression(int id, float x) { if (id >= 0 && id < 8) voices[id].finger = x; }
    void stop() {
        std::lock_guard<std::mutex> guard(lock);
        for (auto& v : voices) v.cancel();
        if (stream) { stream->stop(); stream->close(); stream.reset(); }
    }
    oboe::DataCallbackResult onAudioReady(oboe::AudioStream*, void* data, int32_t frames) override {
#ifdef __aarch64__   // flush denormals, or decaying resonators can stall the audio thread
        uint64_t fpcr;
        asm volatile("mrs %0, fpcr" : "=r"(fpcr));
        asm volatile("msr fpcr, %0" : : "r"(fpcr | (1u << 24)));
#endif
        float* out = static_cast<float*>(data);
        const size_t size = size_t(frames) * 2;
        if (size > mix.capacity()) { std::fill(out, out + size, 0.f); return oboe::DataCallbackResult::Continue; }
        mix.assign(size, 0.f);   // within capacity: no allocation
        for (auto& v : voices) {
            unsigned t = v.tail.load(std::memory_order_relaxed);
            unsigned n = std::min<unsigned>(v.head.load(std::memory_order_acquire) - t, unsigned(size));
            for (unsigned i = 0; i < n; ++i) mix[i] += v.ring[(t + i) % Voice::SIZE];
            v.tail.store(t + n, std::memory_order_release);
        }
        body->process(mix);
        rooms[std::clamp(int(knobs[9].load()), 0, 2)]->process(mix);
        limit(mix);
        std::copy(mix.begin(), mix.end(), out);
        return oboe::DataCallbackResult::Continue;
    }
    void onErrorAfterClose(oboe::AudioStream*, oboe::Result) override {   // e.g. headphones unplugged
        std::lock_guard<std::mutex> guard(lock);
        if (stream) { stream.reset(); open(); }
    }
};
}
