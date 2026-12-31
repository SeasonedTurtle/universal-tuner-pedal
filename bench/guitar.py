"""Synthetic electric guitar whose true down-tuned version can also be rendered."""
import numpy as np
FS = 48000
OPEN = [40, 45, 50, 55, 59, 64]           # E A D G B E
hz = lambda m: 440 * 2 ** ((m - 69) / 12)

def pluck(midi, dur, fs=FS, amp=1.0, seed=0, decay=1.0):
    """One plucked string: stiff-string partials, pick + pickup position, pickup resonance."""
    n = int(dur * fs); t = np.arange(n) / fs; f0 = hz(midi); rng = np.random.default_rng(seed)
    B = 6e-5 * (110 / f0) ** 0.6; y = np.zeros(n)
    for k in range(1, 90):
        f = k * f0 * np.sqrt(1 + B * k * k)
        if f > 9000: break
        a = abs(np.sin(np.pi * k * .13)) * abs(np.sin(np.pi * k * .09)) / k * 3
        T = decay * 2.6 / (1 + 0.0011 * f)
        y += a * np.exp(-t / T) * np.sin(2 * np.pi * f * t + rng.uniform(-.4, .4))
    w = 2j * np.pi * np.fft.rfftfreq(2 * n, 1 / fs); w0 = 2 * np.pi * 3800
    H = w0 ** 2 / (w ** 2 + w * w0 / 1.4 + w0 ** 2)
    y = np.fft.irfft(np.fft.rfft(y, 2 * n) * H)[:n]
    return amp * y * np.minimum(1, t / .0008)

def strum(frets, dur, shifts=(0,) * 6, gap=.004, lead=.1, **kw):
    """frets: per string or None. shifts: per-string retune. Returns per-string array (6, n)."""
    out = np.zeros((6, int((dur + lead) * FS))); j = 0
    for s, f in enumerate(frets):
        if f is None: continue
        i = int((lead + j * gap) * FS); j += 1
        y = pluck(OPEN[s] + f + shifts[s], dur, seed=s, **kw)[:out.shape[1] - i]
        out[s, i:i + len(y)] = y * .3
    return out
