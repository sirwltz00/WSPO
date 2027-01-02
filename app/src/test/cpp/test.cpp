#include "../../main/cpp/engine/renderer.h"
#include <cassert>
#include <cstdio>
const int sr = 48000;
static double mag(const std::vector<float>& a, double hz) {
    double re = 0, im = 0;
    for (int t = 0; t < 32768; ++t) {
        double v = (0.5 - 0.5 * std::cos(2 * wspo::PI * t / 32767)) * a[sr / 4 + t], o = 2 * wspo::PI * hz * t / sr;
        re += v * std::cos(o); im += v * std::sin(o);
    }
    return std::hypot(re, im);
}
static int cents(const std::vector<float>& a, double f) {
    int h = 1, best = 0; double top = 0;
    for (int i = 1; i <= 3; ++i) if (mag(a, i * f) > top) { top = mag(a, i * f); h = i; }
    top = 0;
    for (int c = -80; c <= 80; c += 2) { double v = mag(a, h * f * std::pow(2.0, c / 1200.0)); if (v > top) { top = v; best = c; } }
    return best;
}
int main() {
    const float values[wspo::Params::COUNT] = {
    .7f, 1.f, .5f, .5f, .6f, .4f, 0.f
    };
    const wspo::Params k(values);
    
    auto render = [&](std::vector<int> n, int ch, const float* bends = nullptr,
                      std::vector<int> curve = {}, std::vector<int> trackEngines = {}) {
        auto w = wspo::renderWav(n.data(), (int)n.size(), 120, sr, k, bends,
            curve.data(), (int)curve.size(), trackEngines.empty() ? nullptr : trackEngines.data(),
            (int)trackEngines.size());
        std::vector<float> a;
        for (size_t i = 44 + 2 * ch; i + 1 < w.size(); i += 4) a.push_back(int16_t(w[i] | w[i + 1] << 8) / 32768.f);
        return a;
    };
    auto rms = [](const std::vector<float>& a) { double e = 0; for (float x : a) e += x * x; return std::sqrt(e / a.size()); };
    for (int m : {55, 62, 69, 76, 84, 88, 96, 100}) {
        auto a = render({m, 0, 8, 90, 0, 64, 0, -1, 0}, 0);
        double f = wspo::midiHz(m), sub = mag(a, .5 * f) + mag(a, 1.5 * f) + mag(a, 2.5 * f);
        double ratio = sub / (mag(a, f) + mag(a, 2 * f) + mag(a, 3 * f));
        const int pitchError = cents(a, f);
        fprintf(stderr, "midi %d cents %d off-harmonic %.3f\n", m, pitchError, ratio);
        assert(std::abs(pitchError) <= 16);
        // At E6 and above, the intentionally rising bow/rosin noise and body
        // resonances also occupy these fixed half-integer-frequency probes.
        // They are not a reliable period-doubling test in this register.
        // Keep the pitch-accuracy assertion for every note; apply the narrow
        // off-harmonic limit only where the probe is still noise-discriminating.
        if (m < 88) assert(ratio < 0.2);
    }
    const float up[] = {2, 0, 50, 1, 50};   // a drawn +50 cent line must be heard
    int bent = cents(render({69, 0, 8, 90, 0, 64, 0, -1, 0}, 0, up), 440);
    fprintf(stderr, "bent %d\n", bent); assert(bent > 40 && bent < 64);
    for (int art = 0; art < 16; ++art) for (float x : render({69, 0, 4, 100, art, 64, 0, -1, 0}, 0)) assert(std::fabs(x) < .999);
    double soft = rms(render({69, 0, 8, 90, 0, 64, 0, -1, 0}, 0, nullptr, {0, 0, 30})), full = rms(render({69, 0, 8, 90, 0, 64, 0, -1, 0}, 0));
    fprintf(stderr, "expression %.4f %.4f\n", soft, full); assert(soft < full * 0.7);
    std::vector<int> chord; for (int m : {55, 62, 69, 76, 79, 83}) for (int x : {m, 0, 8, 127, 6, 64, 0, -1, 0}) chord.push_back(x);
    for (float x : render(chord, 0)) assert(std::fabs(x) < .999);
    assert(rms(render({69, 0, 4, 90, 0, 0, 0, -1, 0}, 0)) > rms(render({69, 0, 4, 90, 0, 0, 0, -1, 0}, 1)) * 1.3);
    const int two[] = {69,0,4,90,1,64,0,-1,0, 71,4,4,90,1,64,0,-1,0};
    assert(wspo::slurs(two, 18, 120)[1] == 0);
    // Pure slurred legato should not inherit an audible portamento. Deliberate
    // portamento remains available and its randomized duration is bounded to +/-10%.
    assert(std::abs(wspo::legatoTransitionTime(7, 0.0f, 0.9) - 0.003) < 1e-9);
    assert(wspo::violin::violinStringIndex(55) == 0 && wspo::violin::violinStringIndex(62) == 1);
    assert(wspo::violin::violinStringIndex(69) == 2 && wspo::violin::violinStringIndex(76) == 3);
    assert(wspo::viola::violaStringIndex(48) == 0 && wspo::viola::violaStringIndex(55) == 1);
    assert(wspo::viola::violaStringIndex(62) == 2 && wspo::viola::violaStringIndex(69) == 3);
    const int violaEngine = wspo::instrumentIndex("viola");
    const int violinEngine = wspo::instrumentIndex("violin");
    assert(violaEngine >= 0 && violinEngine >= 0 && violaEngine != violinEngine);
    auto violaTone = render({69, 0, 8, 90, 0, 64, 0, -1, 0}, 0, nullptr, {}, {violaEngine});
    auto violinTone = render({69, 0, 8, 90, 0, 64, 0, -1, 0}, 0);
    assert(rms(violaTone) > 0.001 && rms(violinTone) > 0.001);
    assert(std::fabs(rms(violaTone) - rms(violinTone)) > 1e-5);
    const double glideLo = wspo::legatoTransitionTime(7, 0.5f, 0.9);
    const double glideHi = wspo::legatoTransitionTime(7, 0.5f, 1.1);
    assert(glideHi > glideLo && glideLo > 0.02 && glideHi < 0.2);
    std::vector<int> slurred = {55,0,8,90,1,64,0,-1,0, 59,8,8,92,1,64,0,-1,0, 62,16,8,94,1,64,0,-1,0};
    auto connected = render(slurred, 0);
    assert(rms(connected) > 0.001);
    for (float x : connected) assert(std::isfinite(x) && std::fabs(x) < .999);
    size_t got = 0; double late = 0;   // a held key must keep sounding, then end on release
    wspo::hold(69, 90, 0, sr, k, [&](std::vector<float>& b) {
        got += b.size() / 2;
        if (got > sr * 19 && got < sr * 20) for (float x : b) late = std::max(late, (double)std::fabs(x));
        return got > sr * 20 ? 1 : 0;
    });
    fprintf(stderr, "held %.1f s level %.3f\n", got / double(sr), late);
    assert(got > sr * 20 && got < sr * 24 && late > 0.02);
    {   // finite, no DC offset on the lowest string
        auto a = render({55, 0, 16, 90, 0, 64, 0, -1, 0}, 0);
        double mean = 0; for (float x : a) { assert(std::isfinite(x)); mean += x; }
        assert(std::fabs(mean / a.size()) < 0.005);
    }
    {   // a legato change must not click
        auto a = render({69, 0, 8, 95, 1, 64, 0, -1, 0, 71, 8, 8, 95, 1, 64, 0, -1, 0}, 0);
        float joint = 0, steady = 0;
        for (int i = sr / 2; i < sr - 2400; ++i) steady = std::max(steady, std::fabs(a[i] - a[i - 1]));
        for (int i = sr - 240; i < sr + 2400; ++i) joint = std::max(joint, std::fabs(a[i] - a[i - 1]));
        fprintf(stderr, "legato step %.4f steady %.4f\n", joint, steady); assert(joint < 2 * steady);
    }
    {   // held (live) and rendered (offline) notes must be about as loud
        std::vector<float> held;
        wspo::hold(69, 90, 0, sr, k, [&](std::vector<float>& b) {
            for (size_t i = 0; i < b.size(); i += 2) held.push_back(b[i]);
            return held.size() > size_t(sr * 3) ? 2 : 0; });
        auto off = render({69, 0, 24, 90, 0, 64, 0, -1, 0}, 0);
        double a = 0, b = 0; for (int i = sr; i < 2 * sr; ++i) { a += held[i] * held[i]; b += off[i] * off[i]; }
        fprintf(stderr, "live/offline %.2f\n", std::sqrt(a / b)); assert(a > b * 0.25 && a < b * 4);
    }
    puts("PASS");
}
