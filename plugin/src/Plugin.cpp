// DAW wrapper around the pedal: guitar in E standard in, chosen tuning out.
#include "DistrhoPlugin.hpp"
#include "extra/ScopedDenormalDisable.hpp"
#include "../../dsp/universal_tuner.h"
#include <atomic>

START_NAMESPACE_DISTRHO

struct Tuning { const char* name; float semitones; bool drop; };
static const Tuning TUNINGS[] = {
    {"E standard", 0, false},   {"Eb standard", -1, false}, {"D standard", -2, false}, {"C# standard", -3, false},
    {"C standard", -4, false},  {"B standard", -5, false},  {"Bb standard", -6, false}, {"A standard", -7, false},
    {"Drop D", 0, true},   {"Drop C#", -1, true}, {"Drop C", -2, true}, {"Drop B", -3, true},
    {"Drop Bb", -4, true}, {"Drop A", -5, true},  {"Drop G#", -6, true},
};
static const int COUNT = sizeof(TUNINGS) / sizeof(TUNINGS[0]);

class UniversalTunerPlugin : public Plugin {
public:
    UniversalTunerPlugin() : Plugin(kParams, 0, 0), pedal(new ut::UniversalTuner) {
        value[kTuning] = 0; value[kBright] = 3800; value[kBypass] = 0;
        start();
    }
    ~UniversalTunerPlugin() override { delete pedal; }

protected:
    enum { kTuning, kBright, kBypass, kParams };

    const char* getLabel() const override { return "UniversalTuner"; }
    const char* getDescription() const override { return "Play an E-standard guitar in any lower standard or drop tuning."; }
    const char* getMaker() const override { return "SeasonedTurtle"; }
    const char* getHomePage() const override { return DISTRHO_PLUGIN_URI; }
    const char* getLicense() const override { return "See repository"; }
    uint32_t getVersion() const override { return d_version(0, 1, 0); }

    void initParameter(uint32_t i, Parameter& p) override {
        p.hints = kParameterIsAutomatable;
        if (i == kTuning) {
            p.name = "Tuning"; p.symbol = "tuning"; p.hints |= kParameterIsInteger;
            p.ranges = ParameterRanges(0, 0, COUNT - 1);
            p.enumValues.count = COUNT; p.enumValues.restrictedMode = true;
            ParameterEnumerationValue* v = p.enumValues.values = new ParameterEnumerationValue[COUNT];
            for (int t = 0; t < COUNT; t++) { v[t].label = TUNINGS[t].name; v[t].value = (float)t; }
        } else if (i == kBright) {
            p.name = "Pickup brightness"; p.symbol = "brightness"; p.unit = "Hz";
            p.ranges = ParameterRanges(3800, 2500, 6000);
        } else {
            p.initDesignation(kParameterDesignationBypass);
        }
    }
    float getParameterValue(uint32_t i) const override { return value[i]; }
    void setParameterValue(uint32_t i, float v) override { value[i] = v; changed = true; }

    void activate() override { start(); }
    void sampleRateChanged(double) override { start(); }

    void run(const float** in, float** out, uint32_t frames) override {
        const ScopedDenormalDisable noDenormals;
        if (changed.exchange(false)) apply();
        const float target = value[kBypass] > 0.5f ? 0.f : 1.f;
        for (uint32_t i = 0; i < frames; i++) {
            const float dryL = in[0][i], dryR = in[1][i], x = 0.5f * (dryL + dryR), y = pedal->process(&x);
            wet += fade * (target - wet);
            out[0][i] = wet * y + (1 - wet) * dryL; out[1][i] = wet * y + (1 - wet) * dryR;
        }
    }

private:
    ut::UniversalTuner* const pedal;
    std::atomic<float> value[kParams];
    std::atomic<bool> changed{true};
    float wet = 1, fade = 0.005f;

    void start() { pedal->init((float)getSampleRate(), ut::MONO); changed = false; apply(); }
    void apply() {
        int t = (int)(value[kTuning] + 0.5f); t = t < 0 ? 0 : t >= COUNT ? COUNT - 1 : t;
        pedal->setPickup(value[kBright], 1.4f);
        pedal->setTuning(TUNINGS[t].semitones, TUNINGS[t].drop);
    }
    DISTRHO_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(UniversalTunerPlugin)
};

Plugin* createPlugin() { return new UniversalTunerPlugin(); }

END_NAMESPACE_DISTRHO
