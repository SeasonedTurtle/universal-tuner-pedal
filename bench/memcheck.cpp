// Runs every input mode at common sample rates under the memory checker.
// g++ -g -O1 -fsanitize=address,undefined bench/memcheck.cpp -o /tmp/memcheck && /tmp/memcheck
#include "../dsp/universal_tuner.h"
#include <stdio.h>
static ut::UniversalTuner t;
static ut::NoteFinder finder;
int main() {
    static const int chord[5][3] = {{0, 5, 10}, {3, 3, 3}, {0, 7, 12}, {5, 5, 5}, {20, 20, 20}};
    const float rates[] = {44100, 48000, 96000};
    const ut::Input modes[] = {ut::MONO, ut::LOW_SPLIT, ut::HEX};
    for (float fs : rates) {
        finder.init(fs);
        if (finder.tableOverflows()) { printf("tables too small at %g Hz\n", fs); return 1; }
        for (ut::Input mode : modes) {
            t.init(fs, mode); t.setTuning(-2, true);
            float peak = 0; const int step = (int)(fs * 0.3f);
            for (int i = 0; i < step * 5; i++) {
                float in[6] = {0};
                for (int j = 0; j < 3; j++) for (int k = 1; k < 12; k++)
                    in[mode == ut::HEX ? j : 0] += 0.05f / k * expf(-3.f * (i % step) / fs)
                        * sinf(6.2831853f * ut::noteHz(40 + chord[i / step][j]) * k * (i % step) / fs);
                float y = fabsf(t.process(in));
                if (!(y < 2)) { printf("bad output %g at %g Hz\n", y, fs); return 1; }
                if (y > peak) peak = y;
            }
            if (peak < 0.05f) { printf("no output at %g Hz\n", fs); return 1; }
        }
    }
    puts("memcheck passed");
}
