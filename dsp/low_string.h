// Drop tunings from an ordinary jack: works out which notes are sounding, then
// pulls the low E string's part out of the mix so it can be shifted further.
#pragma once
#include "shifter.h"

namespace ut {

static inline float noteHz(int midi) { return 440.f * powf(2.f, (midi - 69) / 12.f); }

struct Notes {
    int root, count;                 // count includes the root
    int above[5];                    // semitones above the root
    bool operator==(const Notes& o) const {
        if (root != o.root || count != o.count) return false;
        for (int i = 0; i < count - 1; i++) if (above[i] != o.above[i]) return false;
        return true;
    }
};

// Fits every plausible note or chord to the last 35 ms and returns the best one.
// (An FFT that short cannot tell E2 from A2; fitting known chords can.)
class NoteFinder {
public:
    void init(float rate) {
        D = (int)(rate / 6000.f + 0.5f); fd = rate / D;
        M = (int)(WINDOW * fd); if (M > MAXM) M = MAXM;
        for (int i = 0; i < MAXM; i++) ring[i] = 0;
        w = phase = 0;
        lp[0].init(rate); lp[1].init(rate);
        for (int i = 0; i < M; i++) win[i] = 0.55f - 0.5f * cosf(6.2831853f * (i + 1) / (M + 1));
        int c = 0;
        for (int m = 0; m < NOTES; m++) {
            float f = noteHz(LOWEST + m); first[m] = c; parts[m] = 0;
            for (int k = 1; k * f < TOP; k++) parts[m]++;
            for (int q = 0; q < 2; q++) for (int k = 1; k <= parts[m]; k++, c++)
                for (int i = 0; i < M; i++) {
                    float a = 6.2831853f * k * f * i / fd;
                    col[c][i] = q ? sinf(a) : cosf(a);
                }
        }
        cols = c; hyps = used = dropped = 0;
        static const int S[SHAPES][6] = {{0}, {1, 5}, {1, 7}, {1, 12}, {1, 3}, {1, 4}, {2, 5, 10}, {2, 7, 12}, {3, 7, 12, 16},
                                     {3, 7, 12, 15}, {5, 7, 12, 15, 19, 24}, {5, 7, 12, 16, 19, 24}, {5, 4, 7, 12, 16, 24},
                                     {4, 4, 7, 12, 16}, {4, 7, 12, 15, 19}, {4, 7, 12, 16, 19}, {3, 7, 12, 19}};
        for (int r = LOWEST; r < LOWEST + 32; r++) for (int s = 0; s < SHAPES; s++) {
            if (r >= 57 && S[s][0] > 1) continue;
            Notes n; n.root = r; n.count = S[s][0] + 1;
            for (int i = 0; i < S[s][0]; i++) n.above[i] = S[s][i + 1];
            addHypothesis(n);
        }
    }
    void push(float x) {
        x = lp[1].process(lp[0].process(x));
        if (++phase >= D) { phase = 0; ring[w] = x; w = (w + 1) % MAXM; }
    }
    int tableOverflows() const { return dropped + (cols > MAXC); }   // 0 unless the sizes below are wrong
    static constexpr float WINDOW = 0.035f;

    // False when it is too quiet to tell. `gain` is how much better the answer fits than `current`.
    bool find(Notes& out, const Notes& current, float& gain) {
        float E = 0, b[MAXC];
        for (int i = 0; i < M; i++) { float v = ring[(w + MAXM - M + i) % MAXM]; y[i] = v * win[i]; E += v * y[i]; }
        if (E < 1e-7f * M) return false;
        for (int c = 0; c < cols; c++) { float s = 0; for (int i = 0; i < M; i++) s += col[c][i] * y[i]; b[c] = s; }
        float best = 1e9f, cur = 1e9f; int bi = 0;
        for (int h = 0; h < hyps; h++) {
            float J = score(hyp[h], b, E);
            if (J < best) { best = J; bi = h; }
            if (hyp[h].n == current) cur = J;
        }
        out = hyp[bi].n; gain = cur - best;
        return true;
    }

private:
    static const int SHAPES = 17, LOWEST = 40, NOTES = 56, MAXM = 256, MAXC = 340, MAXN = 96, MAXH = 400, POOL = 900000;
    static constexpr float TOP = 900.f;
    struct LP {
        float b0, a1, a2, z1, z2;
        void init(float fs) {
            float w = 6.2831853f * 1100.f / fs, c = cosf(w), al = sinf(w) * 0.70710678f, n = 1 / (1 + al);
            b0 = (1 - c) * 0.5f * n; a1 = -2 * c * n; a2 = (1 - al) * n; z1 = z2 = 0;
        }
        float process(float x) {
            float y = b0 * x + z1; z1 = 2 * b0 * x - a1 * y + z2 + 1e-18f; z2 = b0 * x - a2 * y; return y;
        }
    };
    struct Hyp { Notes n; int size, inv; int at[MAXN]; };
    LP lp[2];
    float fd, ring[MAXM], win[MAXM], y[MAXM], col[MAXC][MAXM], pool[POOL];
    int D, M, w, phase, cols, hyps, used, dropped, first[NOTES], parts[NOTES];
    Hyp hyp[MAXH];
    float G[MAXN][MAXN], I[MAXN][MAXN];              // scratch for addHypothesis

    void addHypothesis(const Notes& n) {
        if (hyps == MAXH) return;
        Hyp& h = hyp[hyps]; h.n = n; h.size = 0;
        int need = 2 * parts[n.root - LOWEST];
        for (int i = 0; i < n.count - 1; i++) need += 2 * parts[n.root - LOWEST + n.above[i]];
        if (need > MAXN || used + need * need > POOL) { dropped++; return; }
        for (int i = 0; i < n.count; i++) {
            int m = n.root - LOWEST + (i ? n.above[i - 1] : 0);
            for (int k = 0; k < 2 * parts[m]; k++) h.at[h.size++] = first[m] + k;
        }
        const int N = h.size;
        // Ridge-regularised Gram matrix, inverted through its Cholesky factor.
        for (int i = 0; i < N; i++) for (int j = 0; j <= i; j++) {
            float s = 0; const float *p = col[h.at[i]], *q = col[h.at[j]];
            for (int k = 0; k < M; k++) s += p[k] * q[k] * win[k];
            G[i][j] = s + (i == j ? 1e-3f * M : 0);
        }
        for (int i = 0; i < N; i++) for (int j = 0; j <= i; j++) {
            float s = G[i][j]; for (int k = 0; k < j; k++) s -= G[i][k] * G[j][k];
            G[i][j] = i == j ? sqrtf(s > 1e-6f ? s : 1e-6f) : s / G[j][j];
        }
        for (int c = 0; c < N; c++) for (int i = 0; i < N; i++) {
            float s = i == c; for (int k = c; k < i; k++) s -= G[i][k] * I[k][c];
            I[i][c] = i < c ? 0 : s / G[i][i];
        }
        h.inv = used; used += N * N; hyps++;
        for (int i = 0; i < N; i++) for (int j = 0; j < N; j++) {
            float s = 0; for (int k = i > j ? i : j; k < N; k++) s += I[k][i] * I[k][j];
            pool[h.inv + i * N + j] = s;
        }
    }
    float score(const Hyp& h, const float* b, float E) const {
        const int N = h.size; const float* P = pool + h.inv; float v[MAXN], a[MAXN], fit = 0;
        for (int i = 0; i < N; i++) v[i] = b[h.at[i]];
        for (int i = 0; i < N; i++) { float s = 0; for (int j = 0; j < N; j++) s += P[i * N + j] * v[j]; a[i] = s; fit += s * v[i]; }
        float res = 1 - fit / E; if (res < 0) res = 0;
        float J = logf(res + 0.01f) + 0.1f * h.n.count + 0.02f * N;
        // Every note must bring its own fundamental, or a low note could
        // "explain" any higher one, and must not be negligible.
        float f1[6], mx[6], top = 1e-9f; int c = 0;
        for (int i = 0; i < h.n.count; i++) {
            int n = parts[h.n.root - LOWEST + (i ? h.n.above[i - 1] : 0)]; f1[i] = 0; mx[i] = 1e-9f;
            for (int k = 0; k < n; k++) {
                float m = sqrtf(a[c + k] * a[c + k] + a[c + n + k] * a[c + n + k]);
                if (!k) f1[i] = m;
                if (m > mx[i]) mx[i] = m;
            }
            c += 2 * n; if (mx[i] > top) top = mx[i];
        }
        for (int i = 0; i < h.n.count; i++) {
            float p = 0.2f / (f1[i] / mx[i] + 1e-3f), q = 0.12f / (mx[i] / top + 1e-3f);
            if (p > 1) J += logf(p);
            if (q > 1) J += logf(q);
        }
        return J;
    }
};

// Tracks every harmonic of the known notes at once and returns the low string's share.
// Follows each string's real pitch, since no guitar is perfectly in tune.
class StringSplitter {
public:
    void init(float rate) { fs = rate; P = low = N = 0; hop = (int)(0.004f * fs); }
    void set(const Notes& n) {
        P = low = 0; N = n.count;
        for (int i = 0; i < N; i++) {
            f0[i] = noteHz(n.root + (i ? n.above[i - 1] : 0)); drift[i] = 0;
            float B = 6e-5f * powf(110.f / f0[i], 0.6f);
            for (int k = 1; P < MAXP; k++) {
                float h = k * sqrtf(1 + B * k * k); if (h * f0[i] > 3000) break;
                harm[P] = h; note[P] = i; P++;
            }
            if (!i) low = P;
        }
        // Harmonics that nearly coincide with another string's say nothing about tuning.
        for (int p = 0; p < P; p++) {
            alone[p] = true;
            for (int q = 0; q < P; q++) if (note[q] != note[p] && fabsf(freq(p) - freq(q)) < 14.f) alone[p] = false;
        }
        gain = 2 * 6.2831853f * 12.f / fs;
        for (int p = 0; p < P; p++) tune(p);
        restart();
    }
    void restart() { age = 0; for (int p = 0; p < P; p++) re[p] = im[p] = re0[p] = im0[p] = 0; }
    float process(float x) {
        float sumLow = 0, sum = 0;
        for (int p = 0; p < P; p++) {
            float a = re[p] * c[p] - im[p] * s[p]; im[p] = re[p] * s[p] + im[p] * c[p]; re[p] = a;
        }
        for (int p = 0; p < low; p++) sumLow += re[p];
        for (int p = low; p < P; p++) sum += re[p];
        float r = x - sumLow - sum, g = gain * r;
        for (int p = 0; p < P; p++) re[p] += g;
        if (++age % hop == 0) follow();
        // Whatever fits no harmonic (pick noise, a chord change in progress) follows the low string.
        return x - sum - g * (P - low);
    }
private:
    static const int MAXP = 160;
    float fs, gain, f0[6], drift[6];
    float c[MAXP], s[MAXP], re[MAXP], im[MAXP], re0[MAXP], im0[MAXP], harm[MAXP];
    int P, low, N, hop, age, note[MAXP];
    bool alone[MAXP];

    float freq(int p) const { return harm[p] * f0[note[p]] * (1 + drift[note[p]]); }
    void tune(int p) { float a = 6.2831853f * freq(p) / fs; c[p] = cosf(a); s[p] = sinf(a); }
    void follow() {
        // How far each harmonic's phase ran ahead of its oscillator since last time.
        float all = 1e-10f, num[6] = {0}, den[6] = {0}, T = hop / fs;
        for (int p = 0; p < P; p++) {
            float f = freq(p), a = 6.2831853f * f * T, ca = cosf(a), sa = sinf(a);
            float pr = re0[p] * ca - im0[p] * sa, pi = re0[p] * sa + im0[p] * ca;
            float dot = pr * re[p] + pi * im[p], cross = pr * im[p] - pi * re[p];
            if (alone[p] && f < 1200 && dot > 0) {
                float w = dot * harm[p] * harm[p];
                num[note[p]] += w * (cross / dot) / (6.2831853f * f * T); den[note[p]] += w; all += w;
            }
            re0[p] = re[p]; im0[p] = im[p];
        }
        if (age < (int)(0.010f * fs)) return;
        for (int i = 0; i < N; i++) {
            // A string with little evidence of its own barely moves.
            float e = num[i] / (den[i] + 0.2f * all); e = e > 0.004f ? 0.004f : e < -0.004f ? -0.004f : e;
            drift[i] += 0.25f * e;
            drift[i] = drift[i] > 0.02f ? 0.02f : drift[i] < -0.02f ? -0.02f : drift[i];   // 35 cents
        }
        for (int p = 0; p < P; p++) tune(p);
    }
};

class MonoDrop {
public:
    void init(float rate) {
        fs = rate; finder.init(rate);
        for (int i = 0; i < 2; i++) { sc[i].split.init(rate); sc[i].low.init(rate); sc[i].rest.init(rate); sc[i].kind = ALL_REST; }
        for (int i = 0; i < H; i++) hist[i] = 0;
        cur = 0; fade = fadeLen = 0; w = 0; timer = 0; since = 1 << 20; agree = 0; now = cand = Notes();
        decideAt = (int)((NoteFinder::WINDOW + 0.001f) * fs); hop = (int)(0.012f * fs);
    }
    void setRatios(float low, float rest) {
        for (int i = 0; i < 2; i++) { sc[i].low.setRatio(low); sc[i].rest.setRatio(rest); }
    }
    const Notes& notes() const { return now; }

    // Returns the two halves so each can get its own tone correction.
    void process(float x, bool onset, float& low, float& rest) {
        w = (w + 1) & (H - 1); hist[w] = x; finder.push(x);
        if (since < (1 << 20)) ++since;
        // A trigger while a decision is pending never postpones it: buzzy tones retrigger constantly.
        if (onset && since >= decideAt) { since = 0; timer = decideAt; agree = 0; }
        else if (--timer <= 0) { timer = hop; decide(); }
        sc[cur].run(x, onset, low, rest);
        if (fade < fadeLen) {
            float a, b, t = (fade + 0.5f) / fadeLen; ++fade;
            sc[cur ^ 1].run(x, onset, a, b);
            low = t * low + (1 - t) * a; rest = t * rest + (1 - t) * b;
        }
    }

private:
    enum Kind { ALL_REST, ALL_LOW, SPLIT };
    struct Scene {
        Kind kind; StringSplitter split; SpliceShifter low, rest;
        float lowPart(float x) { return kind == SPLIT ? split.process(x) : kind == ALL_LOW ? x : 0.f; }
        void run(float x, bool onset, float& l, float& r) {
            float e = lowPart(x); l = low.process(e, onset); r = rest.process(x - e, onset);
        }
    };
    static const int H = 8192;
    float fs, hist[H];
    NoteFinder finder;
    Scene sc[2];
    Notes now, cand;
    int cur, fade, fadeLen, w, timer, since, agree, decideAt, hop;

    static Kind kindOf(const Notes& n) {
        // Below A2 only the low string can play it. From there up, only a fourth on top
        // (one finger across the strings) gives the low string away.
        bool low = n.root < 45 || (n.root <= 50 && n.count > 1 && n.above[0] == 5);
        return !low ? ALL_REST : n.count == 1 ? ALL_LOW : SPLIT;
    }
    void decide() {
        Notes n; float gain;
        if (fade < fadeLen || !finder.find(n, now, gain) || n == now) { agree = 0; return; }
        // Right after a pick, believe it at once. While notes ring, demand a steady, clear win.
        bool fresh = since <= decideAt + 2;
        if (!fresh) {
            agree = n == cand ? agree + 1 : 0; cand = n;
            if (agree < 2 || gain < 0.5f) return;
        }
        agree = 0; now = n;
        Kind k = kindOf(n);
        if (k != SPLIT && k == sc[cur].kind) return;
        // Set up the other scene and replay the note so far into it.
        Scene& s = sc[cur ^= 1]; s.kind = k;
        if (k == SPLIT) s.split.set(n);
        s.low.clear(); s.rest.clear();
        int back = since < (int)(0.06f * fs) ? since + (int)(0.004f * fs) : (int)(0.05f * fs);
        if (k == SPLIT) {                            // first pass only learns the tuning
            for (int i = back - 1; i >= 1; i--) s.split.process(hist[(w - i) & (H - 1)]);
            s.split.restart();
        }
        for (int i = back - 1; i >= 1; i--) {
            float x = hist[(w - i) & (H - 1)], e = s.lowPart(x);
            s.low.feed(e); s.rest.feed(x - e);
        }
        fade = 0; fadeLen = (int)(0.006f * fs);
    }
};

}  // namespace ut
