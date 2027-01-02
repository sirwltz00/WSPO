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
    float k[7] = {.7f, 1, .5f, .5f, .6f, .25f, 0};
    auto render = [&](std::vector<int> n, int ch, const float* bends = nullptr, std::vector<int> curve = {}) {
        std::vector<int> packed;
        for (size_t i = 0; i + 6 < n.size(); i += 7) {
            packed.insert(packed.end(), n.begin() + i, n.begin() + i + 7);
            packed.push_back(-1); // Auto portamento
            packed.push_back(0);  // no note effect
        }
        auto w = wspo::renderWav(packed.data(), (int)packed.size(), 120, sr, k, bends, curve.data(), (int)curve.size());
        std::vector<float> a;
        for (size_t i = 44 + 2 * ch; i + 1 < w.size(); i += 4) a.push_back(int16_t(w[i] | w[i + 1] << 8) / 32768.f);
        return a;
    };
    auto rms = [](const std::vector<float>& a) { double e = 0; for (float x : a) e += x * x; return std::sqrt(e / a.size()); };
    auto renderEffect = [&](int effect) {
        const int n[] = {69, 0, 16, 90, 0, 64, 0, -1, effect};
        auto w = wspo::renderWav(n, 9, 120, sr, k);
        std::vector<float> a;
        for (size_t i = 44; i + 3 < w.size(); i += 4) {
            int16_t sample = int16_t(uint16_t(w[i]) | (uint16_t(w[i + 1]) << 8));
            a.push_back(sample / 32768.f);
        }
        return a;
    };
    auto dry = renderEffect(0), vibrato = renderEffect(1), tremolo = renderEffect(2);
    double vibratoDiff = 0, tremoloDiff = 0;
    for (size_t i = 10000; i < dry.size(); ++i) {
        vibratoDiff += std::abs(dry[i] - vibrato[i]);
        tremoloDiff += std::abs(dry[i] - tremolo[i]);
    }
    assert(vibratoDiff > 1.0 && tremoloDiff > 1.0); // effects layer over Sustain without replacing it
    for (int m : {55, 62, 69, 76, 84, 88, 96, 100}) {
        auto a = render({m, 0, 8, 90, 0, 64, 0}, 0);
        double f = wspo::midiHz(m), sub = mag(a, .5 * f) + mag(a, 1.5 * f) + mag(a, 2.5 * f);
        double ratio = sub / (mag(a, f) + mag(a, 2 * f) + mag(a, 3 * f));
        fprintf(stderr, "midi %d cents %d sub %.3f\n", m, cents(a, f), ratio);
        assert(std::abs(cents(a, f)) <= 16 && ratio < 0.2);
    }
    const float up[] = {2, 0, 50, 1, 50};   // a drawn +50 cent line must be heard
    int bent = cents(render({69, 0, 8, 90, 0, 64, 0}, 0, up), 440);
    fprintf(stderr, "bent %d\n", bent); assert(bent > 40 && bent < 64);
    for (int art = 0; art < 16; ++art) for (float x : render({69, 0, 4, 100, art, 64, 0}, 0)) assert(std::fabs(x) < .999);
    double soft = rms(render({69, 0, 8, 90, 0, 64, 0}, 0, nullptr, {0, 0, 30})), full = rms(render({69, 0, 8, 90, 0, 64, 0}, 0));
    fprintf(stderr, "expression %.4f %.4f\n", soft, full); assert(soft < full * 0.7);
    std::vector<int> chord; for (int m : {55, 62, 69, 76, 79, 83}) for (int x : {m, 0, 8, 127, 6, 64, 0}) chord.push_back(x);
    for (float x : render(chord, 0)) assert(std::fabs(x) < .999);
    assert(rms(render({69, 0, 4, 90, 0, 0, 0}, 0)) > rms(render({69, 0, 4, 90, 0, 0, 0}, 1)) * 1.3);
    const int two[] = {69,0,4,90,1,64,0,-1,0, 71,4,4,90,1,64,0,-1,0};
    assert(wspo::slurs(two, 18, 120)[1] == 0);
    // Auto portamento adapts to note length and pitch distance; explicit presets override it.
    wspo::N from{60, 0, 8, 90, 1, 64, 0};
    wspo::N shortTo{62, 4, 4, 90, 1, 64, 0};
    wspo::N longTo{64, 8, 16, 90, 1, 64, 0};
    wspo::N jumpTo{81, 8, 16, 90, 1, 64, 0};
    assert(std::abs(wspo::portamentoAmount(from, shortTo, 120) - .25f) < 1e-6);
    assert(std::abs(wspo::portamentoAmount(from, longTo, 120) - .50f) < 1e-6);
    assert(wspo::portamentoAmount(from, jumpTo, 120) >= .35f && wspo::portamentoAmount(from, jumpTo, 120) <= .40f);
    shortTo.portamento = 0; assert(std::abs(wspo::portamentoAmount(from, shortTo, 120) - .65f) < 1e-6);
    shortTo.portamento = 1; assert(std::abs(wspo::portamentoAmount(from, shortTo, 120) - .45f) < 1e-6);
    shortTo.portamento = 2; assert(std::abs(wspo::portamentoAmount(from, shortTo, 120) - .25f) < 1e-6);
    assert(wspo::violinStringIndex(55) == 0 && wspo::violinStringIndex(62) == 1);
    assert(wspo::violinStringIndex(69) == 2 && wspo::violinStringIndex(76) == 3);
    const double glideLo = wspo::legatoTransitionTime(7, 0.5f, 0.9);
    const double glideHi = wspo::legatoTransitionTime(7, 0.5f, 1.1);
    assert(glideHi > glideLo && glideLo > 0.02 && glideHi < 0.2);
    std::vector<int> slurred = {55,0,8,90,1,64,0, 59,8,8,92,1,64,0, 62,16,8,94,1,64,0};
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
        auto a = render({55, 0, 16, 90, 0, 64, 0}, 0);
        double mean = 0; for (float x : a) { assert(std::isfinite(x)); mean += x; }
        assert(std::fabs(mean / a.size()) < 0.005);
    }
    {   // a legato change must not click
        auto a = render({69, 0, 8, 95, 1, 64, 0, 71, 8, 8, 95, 1, 64, 0}, 0);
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
        auto off = render({69, 0, 24, 90, 0, 64, 0}, 0);
        double a = 0, b = 0; for (int i = sr; i < 2 * sr; ++i) { a += held[i] * held[i]; b += off[i] * off[i]; }
        fprintf(stderr, "live/offline %.2f\n", std::sqrt(a / b)); assert(a > b * 0.25 && a < b * 4);
    }
    puts("PASS");
}
