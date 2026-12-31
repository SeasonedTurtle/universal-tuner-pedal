"""Scores the pedal against the same guitar really tuned down. Exits 1 on a regression.

    pip install numpy && python3 bench/run.py
"""
import os
os.environ.setdefault("OPENBLAS_NUM_THREADS", "1")
import ctypes, subprocess, sys, tempfile
from concurrent.futures import ProcessPoolExecutor
from multiprocessing import get_context
import numpy as np
from guitar import FS, strum

HERE = os.path.dirname(os.path.abspath(__file__))
so = os.path.join(tempfile.mkdtemp(), "ut.so")
subprocess.check_call([os.environ.get("CXX", "g++"), "-O3", "-Wall", "-Wextra", "-shared", "-fPIC", HERE + "/lib.cpp", "-o", so])
L = ctypes.CDLL(so); F = ctypes.c_float; ptr = lambda a: a.ctypes.data_as(ctypes.c_void_p)

def pedal(strings, mode, semis, drop=False):
    x = {1: strings.sum(0)[None], 2: np.stack([strings[0], strings[1:].sum(0)]), 6: strings}[mode]
    x = np.ascontiguousarray(x.T, dtype=np.float32); y = np.zeros(len(x), np.float32)
    L.render(ptr(x), ptr(y), len(x), F(FS), mode, F(semis), int(drop)); return y

def onsets(x):
    x = np.ascontiguousarray(x, dtype=np.float32); return L.onsets(ptr(x), len(x), F(FS))

def cheap(strings, semis, win=.05):
    """Ordinary two-tap delay-line shifter, for comparison."""
    x = strings.sum(0); n = np.arange(len(x)); W = win * FS; ph = n * (1 - 2 ** (semis / 12)) / W; y = 0
    for q in (0, .5):
        p = (ph + q) % 1; y = y + np.sin(np.pi * p) ** 2 * np.interp(n - p * W, n, x, left=0)
    return y

def mud(y, truth, a=.25, b=2.65):
    """Energy more than 1 Hz away from any true partial, dB relative to all energy. Lower is cleaner."""
    s = slice(int(a * FS), int(b * FS)); w = np.blackman(s.stop - s.start)
    Y, T = (abs(np.fft.rfft(z[s] * w)) ** 2 for z in (y, truth)); f = np.fft.rfftfreq(len(w), 1 / FS)
    k = int(b - a); near = np.convolve(T > T.max() * 1e-6, np.ones(2 * k + 1), "same") > 0; c = f < 5000
    return 10 * np.log10(Y[~near & c].sum() / Y[c].sum() + 1e-12)

def chug(frets, retune=(0,) * 6, bpm=180, count=24):
    """Fast muted sixteenth notes. Returns strings and pick times."""
    step = int(15 / bpm * FS); out = np.zeros((6, step * count + FS)); at = [int(.1 * FS) + k * step for k in range(count)]
    z = strum(frets, .5, retune, gap=.0015, lead=0, decay=.06)[:, :step] * np.minimum(1, np.arange(step, 0, -1) / 100)
    for i in at: out[:, i:i + step] += z
    return out, at

def lag(y, at):
    """ms from the pick until half of each note's energy has arrived"""
    r = []
    for i in at[2:]:
        c = np.cumsum(np.square(y[i:i + int(.075 * FS)], dtype=float)); r.append(np.searchsorted(c, c[-1] / 2) / FS * 1e3)
    return np.mean(r)

X = None; bad = []
def check(ok, what):
    if not ok: bad.append(what)

SHAPES = {"open low E": (0, X, X, X, X, X), "power chord": (0, 2, 2, X, X, X), "one-finger bar": (0, 0, 0, X, X, X), "open Em": (0, 2, 2, 0, 0, 0)}
def job_mud(a):
    name, st = a; fr = SHAPES[name]; s = strum(fr, 2.7); t = strum(fr, 2.7, (st,) * 6).sum(0)
    return mud(cheap(s, st), t), mud(pedal(s, 1, st), t), mud(pedal(s, 6, st), t)

def job_drop(a):
    name, label, st = a; fr = SHAPES[name]; s = strum(fr, 2.7); t = strum(fr, 2.7, (st - 2,) + (st,) * 5).sum(0)
    return mud(pedal(s, 2, st, True), t), mud(pedal(s, 6, st, True), t)

def job_chug(st):
    fr = SHAPES["power chord"]; s, at = chug(fr); t = lag(chug(fr, (st,) * 6)[0].sum(0), at)
    return lag(cheap(s, st), at) - t, lag(pedal(s, 1, st), at) - t, onsets(s.sum(0))

def job_false(name): return onsets(strum(SHAPES[name], 2.7, gap=0).sum(0)) - 1

A = [(n, st) for n in SHAPES for st in (-2, -4, -7)]
B = [(n, l, st) for n in SHAPES for l, st in (("Drop D", 0), ("Drop C", -2), ("Drop A", -5))]
with ProcessPoolExecutor(min(4, os.cpu_count() or 1), get_context("fork")) as pool:
    ra, rb, rc, rd = (pool.map(f, a) for f, a in ((job_mud, A), (job_drop, B), (job_chug, (-2, -4, -7)), (job_false, SHAPES)))
    ra, rb, rc, rd = list(ra), list(rb), list(rc), list(rd)

print("MUD, dB (lower = cleaner)       cheap    mono   6-string")
for (name, st), (c, m, h) in zip(A, ra):
    print(f"  {name:16}{st:+d} semis   {c:7.1f} {m:7.1f} {h:8.1f}")
    check(m < c, f"mono worse than cheap: {name} {st}"); check(h < -18, f"6-string mud: {name} {st}")
    if name in ("open low E", "power chord"): check(m < -18, f"mono mud: {name} {st}")

print("\nDROP TUNINGS                    low E split   6-string")
for (name, label, st), (p, h) in zip(B, rb):
    print(f"  {name:16}{label}      {p:9.1f} {h:10.1f}"); check(h < -18, f"drop 6-string: {name} {label}")
    if name != "open Em": check(p < -18, f"drop low E split: {name} {label}")

print("\nFAST CHUGS, ms later than a really down-tuned guitar    cheap    mono")
for st, (c, m, n) in zip((-2, -4, -7), rc):
    print(f"  {st:+d} semis{'':45}{c:6.1f} {m:7.1f}"); check(n == 24, "missed picks")
    check(m < 0.6 * c, f"chug lag {st}")         # slowed-down audio itself takes longer to arrive, so the lag grows with depth
for name, n in zip(SHAPES, rd): check(n == 0, f"false pick attacks: {name}")

silence = pedal(np.zeros((6, FS)), 6, -4, True); check(np.abs(silence).max() < 1e-6, "noise from silence")
print("\nFAILED: " + "; ".join(bad) if bad else "\nall checks passed"); sys.exit(bool(bad))
