// Live playing through Oboe. Each held key synthesises on its own thread a few milliseconds ahead;
// the callback keeps separate instrument-body buses and mixes them into one shared room.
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

// A pooled voice: one long-lived worker thread feeding a single-producer/single-consumer ring.
struct Voice : Sink {
    static constexpr unsigned SIZE = 4096, AHEAD = 1024;
    float ring[SIZE] = {};
    // Each queued stereo frame keeps the engine that generated it. A voice may be
    // reassigned before the audio callback has drained its previous note tail.
    int ringEngine[SIZE / 2] = {};
    std::atomic<unsigned> head{0}, tail{0}, wanted{0};
    std::atomic<bool> sounding{false}, released{false};
    std::atomic<float> finger{-1};
    std::atomic<int> selectedEngine{0};
    // Frozen for one worker render generation so a stolen/reassigned voice cannot
    // relabel its final buffered samples with the next note's instrument.
    std::atomic<int> renderingEngine{0};
    const std::atomic<float>* knobs = nullptr;
    Params params;
    unsigned playing = 0, count = 0;
    int midi = 69, vel = 90, art = 0;
    bool quit = false;
    std::mutex m;
    std::condition_variable wake;
    std::thread worker;

    void refresh() {
        float k[Params::COUNT];
        for (int i = 0; i < Params::COUNT; ++i) k[i] = knobs[i].load();
        params = k;
    }
    int push(float l, float r) override {
        if ((count++ & 127) == 0) refresh();
        unsigned h = head.load(std::memory_order_relaxed);
        while (h - tail.load(std::memory_order_acquire) >= AHEAD) {
            if (wanted.load() != playing) return 2;
            std::this_thread::sleep_for(std::chrono::microseconds(700));
        }
        ring[h % SIZE] = l;
        ring[(h + 1) % SIZE] = r;
        ringEngine[(h % SIZE) / 2] = renderingEngine.load(std::memory_order_relaxed);
        head.store(h + 2, std::memory_order_release);
        return wanted.load() != playing ? 2 : released ? 1 : 0;
    }
    double expression() const override { return finger.load(); }

    void run() {
        setpriority(PRIO_PROCESS, 0, -16);
        for (;;) {
            std::vector<N> line;
            int engineIndex = 0;
            {
                std::unique_lock<std::mutex> g(m);
                wake.wait(g, [&] { return quit || (sounding && wanted.load() != playing); });
                if (quit) return;
                playing = wanted.load();
                count = 0;
                engineIndex = selectedEngine.load(std::memory_order_relaxed);
                renderingEngine.store(engineIndex, std::memory_order_relaxed);
                line = {{midi, 0, 1 << 22, vel, art, 64, 0}};
            }
            refresh();
            resolve(line, 120);
            instrument(engineIndex).perform(RATE, line, params, *this);
            std::lock_guard<std::mutex> g(m);
            if (wanted.load() == playing) sounding = false;
        }
    }

    void start(int note, int velocity, int articulation, int engineIndex) {
        {
            std::lock_guard<std::mutex> g(m);
            midi = note; vel = velocity; art = articulation;
            selectedEngine.store(engineIndex, std::memory_order_relaxed);
            released = false; finger = -1; sounding = true; ++wanted;
        }
        wake.notify_one();
    }
    void cancel() {
        std::lock_guard<std::mutex> g(m);
        sounding = false;
        ++wanted;
    }
    ~Voice() override {
        {
            std::lock_guard<std::mutex> g(m);
            quit = true;
            ++wanted;
        }
        wake.notify_one();
        if (worker.joinable()) worker.join();
    }
};

class Engine : public oboe::AudioStreamDataCallback, public oboe::AudioStreamErrorCallback {
    static constexpr size_t MAX_BLOCK_FLOATS = 8192;
    std::array<Voice, 8> voices;
    std::array<std::atomic<float>, Params::COUNT> knobs{};
    std::shared_ptr<oboe::AudioStream> stream;
    std::vector<std::unique_ptr<Resonator>> bodies;
    std::vector<std::vector<float>> stems;
    std::vector<std::unique_ptr<std::atomic<bool>>> activeStems;
    std::unique_ptr<acoustics::Reverb> rooms[3];
    std::vector<float> mix;
    std::mutex lock;
    unsigned notes = 0, age[8] = {};

    bool open() {
        oboe::AudioStreamBuilder b;
        b.setFormat(oboe::AudioFormat::Float)->setChannelCount(2)->setSampleRate(RATE)
         ->setSampleRateConversionQuality(oboe::SampleRateConversionQuality::Medium)
         ->setPerformanceMode(oboe::PerformanceMode::LowLatency)->setSharingMode(oboe::SharingMode::Exclusive)
         ->setUsage(oboe::Usage::Media)->setDataCallback(this)->setErrorCallback(this);
        if (b.openStream(stream) != oboe::Result::OK) { stream.reset(); return false; }
        if (stream->requestStart() != oboe::Result::OK) {
            stream->close(); stream.reset(); return false;
        }
        return true;
    }

public:
    Engine() {
        const int count = instrumentCount();
        bodies.reserve(count);
        stems.resize(count);
        activeStems.reserve(count);
        for (int i = 0; i < count; ++i) {
            bodies.push_back(instrument(i).resonator(RATE));
            stems[static_cast<size_t>(i)].reserve(MAX_BLOCK_FLOATS);
            activeStems.push_back(std::make_unique<std::atomic<bool>>(false));
        }
        mix.reserve(MAX_BLOCK_FLOATS);
    }

    void controls(const float* k) {
        for (int i = 0; i < Params::COUNT; ++i) knobs[i] = k[i];
    }

    int noteOn(int midi, int vel, int art, int engineIndex, const float (&k)[Params::COUNT]) {
        if (engineIndex < 0 || engineIndex >= instrumentCount()) return -1;
        std::lock_guard<std::mutex> guard(lock);
        controls(k);
        if (!stream) {
            for (int i = 0; i < 3; ++i)
                rooms[i] = std::make_unique<acoustics::Reverb>(RATE, i, Params(k).reverbAmount);
            if (!open()) return -1;
        }
        int pick = -1;
        for (int i = 0; i < 8; ++i) if (!voices[i].sounding) { pick = i; break; }
        if (pick < 0) for (int i = 0; i < 8; ++i)
            if (pick < 0 || voices[i].released > voices[pick].released
                || (voices[i].released == voices[pick].released && age[i] < age[pick])) pick = i;
        Voice& v = voices[pick];
        age[pick] = ++notes;
        if (!v.worker.joinable()) {
            v.knobs = knobs.data();
            v.worker = std::thread([&v] { v.run(); });
        }
        v.start(midi, vel, art, engineIndex);
        return pick;
    }

    void noteOff(int id) { if (id >= 0 && id < 8) voices[id].released = true; }
    void expression(int id, float x) { if (id >= 0 && id < 8) voices[id].finger = x; }

    void stop() {
        std::lock_guard<std::mutex> guard(lock);
        for (auto& v : voices) v.cancel();
        if (stream) { stream->stop(); stream->close(); stream.reset(); }
        for (size_t i = 0; i < bodies.size(); ++i) {
            activeStems[i]->store(false, std::memory_order_release);
            bodies[i] = instrument(static_cast<int>(i)).resonator(RATE);
        }
        for (auto& room : rooms) room.reset();
    }

    oboe::DataCallbackResult onAudioReady(oboe::AudioStream*, void* data, int32_t frames) override {
#ifdef __aarch64__
        uint64_t fpcr;
        asm volatile("mrs %0, fpcr" : "=r"(fpcr));
        asm volatile("msr fpcr, %0" : : "r"(fpcr | (1u << 24)));
#endif
        float* out = static_cast<float*>(data);
        const size_t size = size_t(frames) * 2;
        if (size > MAX_BLOCK_FLOATS) {
            std::fill(out, out + size, 0.f);
            return oboe::DataCallbackResult::Continue;
        }
        mix.assign(size, 0.f);
        for (auto& stem : stems) stem.assign(size, 0.f);

        for (auto& v : voices) {
            unsigned t = v.tail.load(std::memory_order_relaxed);
            const unsigned n = std::min<unsigned>(v.head.load(std::memory_order_acquire) - t, unsigned(size));
            // head/tail advance in stereo pairs, and the producer publishes samples and
            // their engine tags together with the release/acquire head synchronization.
            for (unsigned i = 0; i + 1 < n; i += 2) {
                const unsigned slot = ((t + i) % Voice::SIZE) / 2;
                const int engineIndex = v.ringEngine[slot];
                if (engineIndex < 0 || engineIndex >= static_cast<int>(stems.size())) continue;
                activeStems[static_cast<size_t>(engineIndex)]->store(true, std::memory_order_release);
                auto& stem = stems[static_cast<size_t>(engineIndex)];
                stem[i] += v.ring[(t + i) % Voice::SIZE];
                stem[i + 1] += v.ring[(t + i + 1) % Voice::SIZE];
            }
            v.tail.store(t + n, std::memory_order_release);
        }

        for (size_t i = 0; i < stems.size(); ++i) {
            if (!activeStems[i]->load(std::memory_order_acquire)) continue;
            bodies[i]->process(stems[i]);
            float peak = 0.f;
            for (size_t sample = 0; sample < size; ++sample) {
                mix[sample] += stems[i][sample];
                peak = std::max(peak, std::abs(stems[i][sample]));
            }
            // Stop processing old instrument buses once their resonant tail is inaudible.
            if (peak < 1.0e-8f) activeStems[i]->store(false, std::memory_order_release);
        }
        const int room = std::clamp(int(knobs[6].load()), 0, 2);
        if (rooms[room]) rooms[room]->process(mix);
        limit(mix);
        std::copy(mix.begin(), mix.end(), out);
        return oboe::DataCallbackResult::Continue;
    }

    void onErrorAfterClose(oboe::AudioStream*, oboe::Result) override {
        std::lock_guard<std::mutex> guard(lock);
        if (stream) { stream.reset(); open(); }
    }
};
}
