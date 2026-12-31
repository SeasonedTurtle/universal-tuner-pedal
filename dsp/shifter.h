// Low-latency downward pitch shifter for guitar.
//
// The read head runs slower than the write head, so its delay grows. Before the
// delay gets long it jumps forward by a whole number of string cycles, found by
// matching the waveform against itself. The input is always an E-standard guitar
// (>= 82 Hz, 12 ms cycle) however low the output goes, so jumps can stay short.
// On a pick attack the head snaps to the newest audio, so attacks are neither
// late nor doubled.
//
// No heap, no libc beyond <math.h>: runs on a microcontroller or in WebAssembly.
#pragma once
#include <math.h>

namespace ut {

// Finds pick attacks. Works on the second difference of the signal, which is mostly
// pick noise: a ringing chord beats, but its beating is low-frequency and stays out.
struct OnsetDetector {
    float x1, x2, fast, hold, aFast, aRise, dHold;
    int refractory, refLen;
    void init(float fs) {
        x1 = x2 = fast = hold = 0; refractory = 0; refLen = (int)(0.035f * fs);
        aFast = 1.f - expf(-1.f / (0.0007f * fs));
        aRise = 1.f - expf(-1.f / (0.010f * fs));    // slower than `fast`, or an attack hides itself
        dHold = expf(-1.f / (0.030f * fs));
    }
    bool process(float x) {
        float h = x - 2.f * x1 + x2; x2 = x1; x1 = x;
        fast += aFast * (h * h - fast);
        bool hit = refractory == 0 && fast > 4.5f * hold + 1e-10f;
        if (hit) refractory = refLen; else if (refractory) --refractory;
        hold = fast > hold ? hold + aRise * (fast - hold) : hold * dHold + 1e-20f;
        return hit;
    }
};

class SpliceShifter {
public:
    void init(float rate) {
        fs = rate; ratio = 1;
        dMin = 0.002f * fs;                          // just over the onset detector's own lag
        dMax = 0.045f * fs;
        clear();
    }
    void clear() {
        for (int i = 0; i < N; i++) buf[i] = 0;
        for (int i = 0; i < ND; i++) dec[i] = 0;
        w = 0; acc = 0; lp = 0; fadePos = fadeLen = 0; sinceOnset = 1 << 20; hop = 0; rho = 1;
        d = dOld = dMin;
    }
    void setRatio(float r) { ratio = r > 1.f ? 1.f : r < 0.4f ? 0.4f : r; }
    float delaySamples() const { return d; }

    void feed(float x) {                             // take in audio without playing it
        w = (w + 1) & (N - 1);
        buf[w] = x;
        lp += 0.25f * (x - lp);
        acc += lp;
        if ((w & (D - 1)) == D - 1) { dec[(w / D) & (ND - 1)] = acc / D; acc = 0; }
    }
    float process(float x, bool onset) {
        feed(x);
        if (sinceOnset < (1 << 20)) ++sinceOnset;

        const float drift = 1.f - ratio;
        d += drift;
        if (fadePos < fadeLen) dOld += drift;

        if (drift < 1e-5f) {                         // unison: settle at minimum delay
            if (d > dMin + 1 && fadePos >= fadeLen) jump(dMin, 0.004f * fs, 1.f);
        } else if (onset) {
            sinceOnset = 0;
            if (d > dMin + 0.001f * fs) jump(dMin, 0.0015f * fs, 0.f);
        } else if (fadePos >= fadeLen && ++hop >= 64) {
            hop = 0;
            trySplice();
        }

        float y = read(d);
        if (fadePos < fadeLen) {
            float t = (fadePos + 0.5f) / fadeLen;
            float b = t * t * (3.f - 2.f * t), a = 1.f - b;
            // Hold loudness constant whatever the match quality.
            float g = 1.f / sqrtf(a * a + b * b + 2.f * rho * a * b);
            y = g * (a * read(dOld) + b * y);
            ++fadePos;
        }
        return y;
    }

private:
    static const int N = 8192, D = 8, ND = N / D;
    float buf[N], dec[ND];
    float fs, ratio, d, dOld, dMin, dMax, acc, lp, rho;
    int w, fadePos, fadeLen, sinceOnset, hop;

    float at(int delay) const { return buf[(w - delay) & (N - 1)]; }
    float read(float delay) const {                  // 4-point Hermite
        int i = (int)delay; float f = delay - i;
        float a = at(i - 1), b = at(i), c = at(i + 1), e = at(i + 2);
        float c1 = 0.5f * (c - a), c2 = a - 2.5f * b + 2.f * c - 0.5f * e;
        float c3 = 0.5f * (e - a) + 1.5f * (b - c);
        return ((c3 * f + c2) * f + c1) * f + b;
    }
    void jump(float to, float len, float corr) {
        dOld = d; d = to; rho = corr < 0 ? 0 : corr;
        fadeLen = (int)len; fadePos = 0; hop = 0;
    }
    // Similarity of the audio behind two delays, 1 = identical.
    float ncc(int a, int b, int len, int step) const {
        float xy = 0, xx = 1e-12f, yy = 1e-12f;
        for (int k = 0; k < len; k += step) {
            float p = at(a + k), q = at(b + k);
            xy += p * q; xx += p * p; yy += q * q;
        }
        return xy / sqrtf(xx * yy);
    }
    void trySplice() {
        const float jMin = 0.0028f * fs;
        float room = d - dMin;
        if (room < jMin) return;
        if (sinceOnset < 0.012f * fs && d < dMax) return;   // leave the attack alone

        // Coarse search on the decimated signal.
        int newest = w / D - ((w & (D - 1)) == D - 1 ? 0 : 1);
        int off = w - (newest * D + D - 1);
        int base = (int)((d - off) / D);
        int lagMax = (int)(room / D), lagMin = (int)(jMin / D);
        const int W = (int)(0.014f * fs / D);
        float best = -2; int bestLag = 0;
        float xx = 1e-12f;
        for (int k = 0; k < W; k++) { float p = dec[(newest - base - k) & (ND - 1)]; xx += p * p; }
        if (xx < 1e-9f) { if (d > dMax) jump(dMin, 0.004f * fs, 0.f); return; }
        for (int lag = lagMin; lag <= lagMax && lag <= base; lag++) {
            float xy = 0, yy = 1e-12f;
            for (int k = 0; k < W; k++) {
                float p = dec[(newest - base - k) & (ND - 1)];
                float q = dec[(newest - base + lag - k) & (ND - 1)];
                xy += p * q; yy += q * q;
            }
            float c = xy / sqrtf(xx * yy);
            if (c > best) { best = c; bestLag = lag; }
        }
        // Be picky while there is room to wait for a better match; settle as it runs out.
        float t = d / dMax; if (t > 1) t = 1;
        if (best < 0.995f - 0.10f * t * t && d < dMax) return;

        // Refine at full rate.
        int di = (int)d, len = (int)(0.010f * fs), lo = bestLag * D - D, hi = bestLag * D + D;
        if (hi > (int)room) hi = (int)room;
        if (lo > hi) lo = hi;
        float bc = -2; int bj = lo;
        for (int j = lo; j <= hi; j++) { float c = ncc(di, di - j, len, 2); if (c > bc) { bc = c; bj = j; } }
        float frac = 0;
        if (bj > lo && bj < hi) {
            float l = ncc(di, di - bj + 1, len, 2), r = ncc(di, di - bj - 1, len, 2), q = l - 2 * bc + r;
            if (q < 0) frac = 0.5f * (l - r) / q;
        }
        jump(d - bj - frac, 0.006f * fs, bc);
    }
};

// Shifting audio down also drags the pickup's own treble peak down, which is what
// makes ordinary shifters sound dull. A really down-tuned guitar keeps its pickup.
// This filter removes the peak from where it was dragged and puts it back.
class ToneRestore {
public:
    void init(float rate) { fs = rate; x1 = x2 = y1 = y2 = 0; set(1, 3800, 1.4f); }
    void set(float ratio, float f0, float q) {
        // Bilinear 2nd-order low-pass denominators at both frequencies, DC gain 1.
        float bz[3], bp[3];
        den(f0 * ratio, q, bz); den(f0, q, bp);
        float g = (bp[0] + bp[1] + bp[2]) / (bz[0] + bz[1] + bz[2]);
        b0 = g * bz[0] / bp[0]; b1 = g * bz[1] / bp[0]; b2 = g * bz[2] / bp[0];
        a1 = bp[1] / bp[0]; a2 = bp[2] / bp[0];
    }
    float process(float x) {
        float y = b0 * x + b1 * x1 + b2 * x2 - a1 * y1 - a2 * y2;
        x2 = x1; x1 = x; y2 = y1; y1 = y + 1e-18f;
        return y;
    }
private:
    float fs, b0, b1, b2, a1, a2, x1, x2, y1, y2;
    void den(float f, float q, float* c) const {
        float w = 6.2831853f * f / fs, al = sinf(w) / (2 * q);
        c[0] = 1 + al; c[1] = -2 * cosf(w); c[2] = 1 - al;
    }
};

}  // namespace ut
