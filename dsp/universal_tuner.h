// The pedal: an E-standard guitar in, any lower standard or drop tuning out.
#pragma once
#include "shifter.h"

namespace ut {

// How the guitar reaches the pedal.
enum Input {
    MONO = 1,        // ordinary jack: every string mixed together
    LOW_SPLIT = 2,   // channel 0 = low E alone, channel 1 = the other five
    HEX = 6          // one channel per string, low E first
};

class UniversalTuner {
public:
    void init(float rate, Input in) {
        input = in; pickupHz = 3800; pickupQ = 1.4f;
        for (int c = 0; c < in; c++) { onset[c].init(rate); voice[c].init(rate); tone[c].init(rate); }
        setTuning(0, false);
    }
    // semitones: 0 (E standard) down to -12. drop: low string two semitones lower still.
    // Drop C, for example, is (-2, true): D standard with the low string at C.
    void setTuning(float semitones, bool drop) {
        for (int c = 0; c < input; c++) {
            float s = semitones;
            // Strings cannot be told apart cleanly on a mono jack, so there a drop tuning
            // becomes the standard tuning with the same lowest note.
            if (drop && (c == 0 || input == MONO)) s -= 2;
            float r = powf(2.f, s / 12.f);
            voice[c].setRatio(r);
            tone[c].set(r, pickupHz, pickupQ);
        }
        semis = semitones; isDrop = drop;
    }
    // Resonance of the guitar's pickup: about 3000 Hz for hot humbuckers, 4500+ for single coils.
    void setPickup(float hz, float q) { pickupHz = hz; pickupQ = q; setTuning(semis, isDrop); }

    float process(const float* in) {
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
    float pickupHz, pickupQ, semis;
    bool isDrop;
};

}  // namespace ut
