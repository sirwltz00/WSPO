#include "../../main/cpp/violin.h"
#include <cassert>
#include <cstdio>
int main() {
    const int sr = 48000;
    for (int m : {55, 62, 69, 76, 84, 88}) {
        std::vector<float> a(sr, 0.f);
        wspo::note(a, sr, m, 0, sr, 90);
        float peak = 0; for (float x : a) { assert(std::isfinite(x)); peak = std::max(peak, std::fabs(x)); }
        double want = sr / wspo::midiHz(m), best = -1e30; int lag = 0;
        auto ac = [&](int l) { double c = 0; for (int i = sr / 4; i < sr / 4 + 8192; ++i) c += a[i] * a[i + l]; return c; };
        for (int l = int(want * 0.4); l <= int(want * 2.5); ++l) best = std::max(best, ac(l));
        for (int l = int(want * 0.4); !lag && l <= int(want * 2.5); ++l)  // first strong peak
            if (ac(l) > 0.85 * best && ac(l) >= ac(l - 1) && ac(l) >= ac(l + 1)) lag = l;
        fprintf(stderr, "midi %d peak %.3f expected period %.2f got %d\n", m, peak, want, lag);
        assert(peak > 0.02f && peak < 1.5f);
        assert(std::fabs(lag - want) <= 1.0 + want * 0.01);
    }
    int n[] = {69, 0, 4, 90};
    auto w = wspo::renderWav(n, 4, 120, sr);
    assert(!std::memcmp(w.data(), "RIFF", 4) && w[22] == 2 && w[34] == 16);
    assert(w.size() == 44 + size_t(sr / 2 + sr) * 4);
    puts("PASS");
}
