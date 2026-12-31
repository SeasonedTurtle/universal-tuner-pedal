// The pedal: an E-standard guitar in, any lower standard or drop tuning out.
#pragma once
#include "low_string.h"

namespace ut {

// How the guitar reaches the pedal.
enum Input {
    MONO = 1,        // ordinary jack: every string mixed together
    LOW_SPLIT = 2,   // channel 0 = low E alone, channel 1 = the other five
    HEX = 6          // one channel per string, low E first
};

class UniversalTuner {
public:
    // Large (about 3 MB): allocate it once, not on the stack.
    void init(float rate, Input in) {
        if (in == MONO) { mono.init(rate); tone[1].init(rate); }
        input = in; pickupHz = 3800; pickupQ = 1.4f;
        for (int c = 0; c < in; c++) { onset[c].init(rate); voice[c].init(rate); tone[c].init(rate); }
        setTuning(0, false);
    }
    // semitones: 0 (E standard) down to -12. drop: low string two semitones lower still.
    // Drop C, for example, is (-2, true): D standard with the low string at C.
    void setTuning(float semitones, bool drop) {
        float rest = powf(2.f, semitones / 12.f), low = drop ? rest * powf(2.f, -2 / 12.f) : rest;
        for (int c = 0; c < input; c++) voice[c].setRatio(c ? rest : low);
        for (int c = 0; c < 6; c++) if (c < input || c == 1) tone[c].set(c ? rest : low, pickupHz, pickupQ);
        mono.setRatios(low, rest);
        semis = semitones; isDrop = drop;
    }
    // Resonance of the guitar's pickup: about 3000 Hz for hot humbuckers, 4500+ for single coils.
    void setPickup(float hz, float q) { pickupHz = hz; pickupQ = q; setTuning(semis, isDrop); }

    float process(const float* in) {
        if (input == MONO && isDrop) {
            float low, rest;
            mono.process(in[0], onset[0].process(in[0]), low, rest);
            return tone[0].process(low) + tone[1].process(rest);
        }
        float y = 0;
        for (int c = 0; c < input; c++)
            y += tone[c].process(voice[c].process(in[c], onset[c].process(in[c])));
        return y;
    }

private:
    Input input;
    OnsetDetector onset[6];
    SpliceShifter voice[6];
    ToneRestore tone[6];
    MonoDrop mono;
    float pickupHz, pickupQ, semis;
    bool isDrop;
};

}  // namespace ut
