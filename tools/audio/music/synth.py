"""Building blocks for the music: oscillators, filters, rooms, loudness and a small sequencer. All computed.
Mono sounds are arrays of N, stereo ones 2 x N."""

import re
from functools import lru_cache

import numba as nb
import numpy as np
from scipy.signal import butter, fftconvolve, lfilter, sosfilt

SR = 44100

rng = np.random.default_rng(9)

jit = nb.njit(cache=True, fastmath=True)


def T(sec):
    return np.arange(int(sec * SR)) / SR


def hz(m):
    return 440.0 * 2 ** ((m - 69) / 12)


def db(x):
    return 10 ** (x / 20)


NAMES = {'C': 0, 'D': 2, 'E': 4, 'F': 5, 'G': 7, 'A': 9, 'B': 11}


def midi(s):
    m = re.fullmatch(r'([A-G])([#b]?)(-?\d)', s)
    return NAMES[m[1]] + {'#': 1, 'b': -1, '': 0}[m[2]] + 12 * (int(m[3]) + 1)


def line(text, at=0.0):
    """'A4:1.5 -:.5 D5:2 | ...' as (beat, length, note); the bars are only for reading. ~ before a note slides into it."""
    out = []
    for bar in text.split('|'):
        for w in bar.split():
            n, d = w.split(':')
            d = float(d)
            if n != '-':
                out.append((at, d, midi(n.strip('~')), n[0] == '~'))
            at += d
    return out


def env(sec, a, d, s, r):
    """Attack, decay to s, held for sec, then let go: longer than sec by r."""
    t = T(sec + r)
    e = np.where(t < a, t / max(a, 1e-4), s + (1 - s) * np.exp(-(t - a) / max(d, 1e-4)))
    k = min(int(sec * SR), len(t) - 1)
    e[k:] = e[k] * np.exp(-(t[k:] - t[k]) / (r / 5))
    n = min(300, len(e))
    e[-n:] *= np.linspace(1, 0, n)
    return e


def decay(sec, tau, a=0.001):
    t = T(sec)
    e = np.exp(-t / tau) * np.minimum(t / max(a, 1e-5), 1)
    n = min(200, len(e))
    e[-n:] *= np.linspace(1, 0, n)
    return e


@jit
def _saw(f, start, shape):
    """shape 0 a saw, else a pulse of that width; corners rounded so that nothing folds back."""
    n = len(f)
    out = np.empty(n)
    p = start
    for i in range(n):
        dt = f[i] / SR
        p += dt
        if p >= 1:
            p -= 1
        def_ = 0.0
        if shape == 0:
            v = 2 * p - 1
            if p < dt:
                x = p / dt
                v -= 2 * x - x * x - 1
            elif p > 1 - dt:
                x = (p - 1) / dt
                v -= x * x + 2 * x + 1
        else:
            v = 1.0 if p < shape else -1.0
            if p < dt:
                x = p / dt
                v += 2 * x - x * x - 1
            elif p > 1 - dt:
                x = (p - 1) / dt
                v += x * x + 2 * x + 1
            q = p + 1 - shape
            if q >= 1:
                q -= 1
            if q < dt:
                x = q / dt
                v -= 2 * x - x * x - 1
            elif q > 1 - dt:
                x = (q - 1) / dt
                v -= x * x + 2 * x + 1
        out[i] = v + def_
    return out


def farr(f, n):
    return np.full(n, float(f)) if np.isscalar(f) else f


def saw(f, n=None, shape=0.0, start=None):
    f = farr(f, n)
    return _saw(f, rng.uniform() if start is None else start, float(shape))


def sine(f, n=None, start=0.0):
    f = farr(f, n)
    return np.sin(2 * np.pi * (np.cumsum(f) / SR + start))


def wander(n, rate, depth):
    """A slow random drift, as players and old circuits have."""
    k = max(int(n / SR * rate) + 3, 4)
    return np.interp(np.linspace(0, k - 1, n), np.arange(k), rng.normal(0, depth, k))


def stack(f, n, voices=7, cents=14, width=0.8, shape=0.0, drift=2.0, vib=(0, 0, 0)):
    """Many of the same note, a little apart in pitch and place."""
    f = farr(f, n)
    n = len(f)
    out = np.zeros((2, n))
    t = np.arange(n) / SR
    for i in range(voices):
        x = (2 * i / (voices - 1) - 1) if voices > 1 else 0.0
        c = x * cents + rng.normal(0, 0.6) + wander(n, 3, drift)
        if vib[0]:
            c = c + vib[1] * np.clip((t - vib[2]) / 0.35, 0, 1) * np.sin(
                2 * np.pi * (vib[0] * (1 + 0.06 * rng.normal()) * t + rng.uniform())
            )
        s = _saw(f * 2 ** (c / 1200), rng.uniform(), float(shape))
        p = width * (x if i % 2 else -x)
        a = (p + 1) * np.pi / 4
        out[0] += s * np.cos(a)
        out[1] += s * np.sin(a)
    return out / np.sqrt(voices)


@jit
def _ladder(x, fc, k, drive):
    s1 = s2 = s3 = s4 = 0.0
    out = np.empty(len(x))
    for i in range(len(x)):
        g = np.tan(np.pi * min(max(fc[i], 20.0), 18000.0) / SR)
        G = g / (1 + g)
        S = (G * G * G * s1 + G * G * s2 + G * s3 + s4) / (1 + g)
        u = (x[i] * (1 + 0.5 * k) - k * S) / (1 + k * G * G * G * G)
        u = np.tanh(u * drive) / drive
        v = (u - s1) * G
        y = v + s1
        s1 = y + v
        v = (y - s2) * G
        y = v + s2
        s2 = y + v
        v = (y - s3) * G
        y = v + s3
        s3 = y + v
        v = (y - s4) * G
        y = v + s4
        s4 = y + v
        out[i] = y
    return out


def ladder(x, fc, res=0.3, drive=1.0):
    """The low-pass of the old synthesizers; res from 0 to 1."""
    fc = farr(fc, x.shape[-1])
    if x.ndim == 2:
        return np.stack([_ladder(c, fc, res * 3.9, drive) for c in x])
    return _ladder(x, fc, res * 3.9, drive)


@jit
def _svf(x, f, q, kind):
    a = b = 0.0
    out = np.empty(len(x))
    k = 1 / q
    for i in range(len(x)):
        g = np.tan(np.pi * min(max(f[i], 15.0), 19000.0) / SR)
        a1 = 1 / (1 + g * (g + k))
        a2 = g * a1
        a3 = g * a2
        v3 = x[i] - b
        v1 = a1 * a + a2 * v3
        v2 = b + a2 * a + a3 * v3
        a = 2 * v1 - a
        b = 2 * v2 - b
        out[i] = v2 if kind == 0 else (x[i] - k * v1 - v2 if kind == 1 else k * v1)
    return out


def _f(x, f, q, kind):
    f = farr(f, x.shape[-1])
    return np.stack([_svf(c, f, q, kind) for c in x]) if x.ndim == 2 else _svf(x, f, q, kind)


def lp(x, f, q=0.707):
    return _f(x, f, q, 0)


def hp(x, f, q=0.707):
    return _f(x, f, q, 1)


def bp(x, f, q=2.0):
    return _f(x, f, q, 2)


def peak(x, f, gain, q=1.0):
    return x + (db(gain) - 1) * bp(x, f, q)


def white(n):
    return rng.uniform(-1, 1, n)


def drive(x, k):
    return np.tanh(x * k) / np.tanh(k)


@lru_cache(None)
def _ir(sec, dark, pre, seed):
    r = np.random.default_rng(seed)
    n = int(sec * SR)
    t = np.arange(n) / SR
    out = []
    for _ in range(2):
        w = r.normal(0, 1, n)
        lo = sosfilt(butter(2, 500, 'low', fs=SR, output='sos'), w) * np.exp(-t * 6.9 / (sec * 1.0)) * 1.0
        mi = sosfilt(butter(2, [500, dark], 'band', fs=SR, output='sos'), w) * np.exp(-t * 6.9 / (sec * 0.85))
        hi = sosfilt(butter(2, dark, 'high', fs=SR, output='sos'), w) * np.exp(-t * 6.9 / (sec * 0.35)) * 0.6
        x = (lo + mi + hi) * (1 - np.exp(-t / 0.006))
        for _ in range(9):
            x[int(r.uniform(0.004, 0.06) * SR)] += r.choice([-1, 1]) * r.uniform(1, 4)
        x = np.concatenate([np.zeros(int(pre * SR)), x])
        out.append(x / np.sqrt(np.sum(x**2)))
    return np.stack(out)


def room(x, sec=1.8, dark=5000, pre=0.015, low=180, seed=1):
    """Only the echo, without the sound itself; the bass stays out of it."""
    if x.ndim == 1:
        x = np.stack([x, x]) * 0.707
    ir = _ir(sec, dark, pre, seed)
    y = hp(x, low)
    n = x.shape[1]
    return np.stack([fftconvolve(y[c], ir[c])[:n] for c in (0, 1)])


def echo(x, sec, back=0.4, dark=3000, times=6):
    """Repeats that go from side to side."""
    if x.ndim == 1:
        x = np.stack([x, x]) * 0.707
    out = np.zeros_like(x)
    w = hp(x, 250)
    d = int(sec * SR)
    g = 1.0
    for k in range(1, times + 1):
        if k * d >= x.shape[1]:
            break
        w = lp(w, dark)
        s = w[::-1] if k % 2 else w
        w0 = s if k % 2 else w
        out[:, k * d :] += (
            np.stack([w0[0] * (1.0 if k % 2 else 0.35), w0[1] * (0.35 if k % 2 else 1.0)])[:, : -k * d] * g
        )
        g *= back
    return out


@jit
def _comp(x, thr, ratio, a, r):
    e = 0.0
    g = np.empty(x.shape[1])
    for i in range(x.shape[1]):
        v = max(abs(x[0, i]), abs(x[1, i]))
        e += (v - e) * (a if v > e else r)
        g[i] = (thr / e) ** (1 - 1 / ratio) if e > thr else 1.0
    return g


def comp(x, thr=-14, ratio=2.5, attack=0.012, release=0.16):
    g = _comp(x, db(thr), ratio, 1 - np.exp(-1 / (attack * SR)), 1 - np.exp(-1 / (release * SR)))
    return x * g


def soft(x, knee=0.6):
    a = np.abs(x)
    r = 0.97 - knee
    return np.where(a < knee, x, np.sign(x) * (knee + r * np.tanh((a - knee) / r)))


def _k(x):
    # shelf and high-pass of ITU-R BS.1770, at 44.1 kHz
    f0, G, Q = 1681.974450955533, 3.999843853973347, 0.7071752369554196
    K = np.tan(np.pi * f0 / SR)
    Vh = 10 ** (G / 20)
    Vb = Vh**0.4996667741545416
    a0 = 1 + K / Q + K * K
    y = lfilter(
        [(Vh + Vb * K / Q + K * K) / a0, 2 * (K * K - Vh) / a0, (Vh - Vb * K / Q + K * K) / a0],
        [1, 2 * (K * K - 1) / a0, (1 - K / Q + K * K) / a0],
        x,
    )
    f0, Q = 38.13547087602444, 0.5003270373238773
    K = np.tan(np.pi * f0 / SR)
    a0 = 1 + K / Q + K * K
    return lfilter([1, -2, 1], [1, 2 * (K * K - 1) / a0, (1 - K / Q + K * K) / a0], y)


def lufs_curve(x, win=0.4, hop=0.1):
    p = sum(_k(c) ** 2 for c in x)
    c = np.concatenate([[0], np.cumsum(p)])
    w, h = int(win * SR), int(hop * SR)
    i = np.arange(0, max(len(p) - w, 1), h)
    return -0.691 + 10 * np.log10((c[np.minimum(i + w, len(p))] - c[i]) / w + 1e-12)


def lufs(x):
    l = lufs_curve(x)
    l = l[l > -70]
    if not len(l):
        return -99.0
    m = 10 * np.log10(np.mean(10 ** (l / 10)))
    l = l[l > m - 10]
    return 10 * np.log10(np.mean(10 ** (l / 10)))


class Song:
    def __init__(self, bpm, bars, beats=4, tail=3.5, swing=0.0):
        self.bpm, self.bars, self.beats, self.swing = bpm, bars, beats, swing
        self.spb = 60 / bpm
        self.len = int(round(bars * beats * self.spb * SR))
        self.n = self.len + int(tail * SR)
        self.tracks, self.kicks = {}, []

    def at(self, beat):
        """Seconds at a beat; swing holds the second of each pair of eighths back."""
        if self.swing:
            whole = np.floor(beat)
            f = beat - whole
            s = 0.5 + self.swing
            f = f * s / 0.5 if f < 0.5 else s + (f - 0.5) * (1 - s) / 0.5
            beat = whole + f
        return beat * self.spb

    def add(self, track, beat, x, gain=1.0, pan=0.0, late=0.0):
        buf = self.tracks.setdefault(track, np.zeros((2, self.n)))
        i = int(max(self.at(beat) + late, 0) * SR)
        if i >= self.n:
            return
        m = min(x.shape[-1], self.n - i)
        if x.ndim == 1:
            a = (pan + 1) * np.pi / 4
            buf[0, i : i + m] += x[:m] * gain * np.cos(a)
            buf[1, i : i + m] += x[:m] * gain * np.sin(a)
        else:
            buf[0, i : i + m] += x[0, :m] * gain * min(1, 1 - pan)
            buf[1, i : i + m] += x[1, :m] * gain * min(1, 1 + pan)

    def kick(self, beat, x, gain=1.0, track='kick'):
        self.kicks.append(self.at(beat))
        self.add(track, beat, x, gain)

    def pump(self, depth=0.6, back=0.22):
        """What is left of the rest as the kick strikes."""
        g = np.ones(self.n)
        m = int(back * SR)
        c = 1 - depth * (1 - np.linspace(0, 1, m) ** 0.8)
        a = int(0.004 * SR)
        for k in self.kicks:
            i = int(k * SR)
            e = min(self.n, i + m)
            np.minimum(g[i:e], c[: e - i], out=g[i:e])
        return np.convolve(g, np.ones(a) / a, 'same')

    def master(self, x, level):
        x = hp(x, 28)
        x = comp(x / (np.abs(x).max() + 1e-9), -13, 2.2)
        x = peak(peak(x, 260, -2, 0.8), 3000, -3, 0.7)  # room for the guns
        x = x * db(level - lufs(x[:, : self.len]))
        return soft(x)


def loop(x, n):
    """The whole of it, with what rings on past the end laid over the start."""
    y = x[:, :n].copy()
    k = min(x.shape[1] - n, n)
    y[:, :k] += x[:, n : n + k]
    return y
