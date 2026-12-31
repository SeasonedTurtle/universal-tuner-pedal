#include "../dsp/universal_tuner.h"
// x is interleaved by channel: x[frame * channels + channel]
extern "C" void render(const float* x, float* y, int frames, float fs, int channels, float semis, int drop) {
    static thread_local ut::UniversalTuner t;
    t.init(fs, (ut::Input)channels);
    t.setTuning(semis, drop);
    for (int i = 0; i < frames; i++) y[i] = t.process(x + i * channels);
}
extern "C" int onsets(const float* x, int n, float fs) {
    ut::OnsetDetector o; o.init(fs); int c = 0;
    for (int i = 0; i < n; i++) c += o.process(x[i]);
    return c;
}
