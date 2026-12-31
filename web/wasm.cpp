#include "../dsp/universal_tuner.h"
static ut::UniversalTuner pedal;
static float in[6 * 128], out[128];
static int channels = 1;
#define API extern "C" __attribute__((visibility("default")))
API float* inPtr() { return in; }
API float* outPtr() { return out; }
API void start(float fs, int ch) { channels = ch; pedal.init(fs, (ut::Input)ch); }
API void tuning(float semis, int drop) { pedal.setTuning(semis, drop); }
API void pickup(float hz) { pedal.setPickup(hz, 1.4f); }
API void run(int n) { for (int i = 0; i < n; i++) out[i] = pedal.process(in + i * channels); }
