#include "../../main/cpp/violin.h"
#include <cassert>
#include <cstdio>
int main() {
    const int sr = 48000;
    float k[9] = {.7f, 1, 0, .5f, .5f, .5f, .6f, .4f, 0};
    auto render = [&](std::vector<int> n, int ch) {
        auto w = wspo::renderWav(n.data(), (int)n.size(), 120, sr, k);
        std::vector<float> a;
        for (size_t i = 44 + 2 * ch; i + 1 < w.size(); i += 4) a.push_back(int16_t(w[i] | w[i + 1] << 8) / 32768.f);
        return a;
    };
    for (int m : {55, 62, 69, 76, 84, 88}) {
        auto a = render({m, 0, 8, 90, 0, 64, 0}, 0);
        double want = sr / wspo::midiHz(m), best = -1e30; int lag = 0;
        auto ac = [&](int l) { double c = 0; for (int i = sr / 4; i < sr / 4 + 8192; ++i) c += a[i] * a[i + l]; return c; };
        for (int l = int(want * .4); l <= int(want * 2.5); ++l) best = std::max(best, ac(l));
        for (int l = int(want * .4); !lag && l <= int(want * 2.5); ++l)
            if (ac(l) > .99 * best && ac(l) >= ac(l - 1) && ac(l) >= ac(l + 1)) lag = l;
        fprintf(stderr, "midi %d period %.1f got %d%s\n", m, want, lag, std::fabs(lag - want) > 1 + want * .01 ? " OFF" : "");
        assert(std::fabs(lag - want) <= 1 + want * .01);
    }
    for (int art = 0; art < 16; ++art) {
        auto a = render({69, 0, 4, 100, art, 64, 0}, 0);
        double peak = 0, e = 0; for (float x : a) { peak = std::max(peak, (double)std::fabs(x)); e += x * x; }
        fprintf(stderr, "art %d peak %.3f rms %.4f\n", art, peak, std::sqrt(e / a.size()));
        assert(peak > .01 && peak < .999);
    }
    assert(!render({69, 0, 4, 90, 1, 64, 0, 71, 4, 4, 90, 1, 64, 0}, 0).empty());
    for (float x : render({69, 0, 4, 90, 0, 0, 0}, 1)) assert(std::fabs(x) < .001);
    puts("PASS");
}
