"""Building blocks for the game's sounds: oscillators, noise, filters, struck metal, rooms. Everything is computed."""
import numpy as np
from scipy.signal import lfilter, fftconvolve, butter, sosfilt

SR = 44100
rng = np.random.default_rng(9)


def seed(n):
    """Starts rng over, the same object, so that whoever imported it draws from the new seed too."""
    rng.bit_generator.state = np.random.default_rng(n).bit_generator.state


def T(sec):
    return np.arange(int(sec * SR)) / SR


def exp(sec, tau, attack=0.001):
    t = T(sec)
    return np.exp(-t / tau) * np.minimum(t / max(attack, 1e-5), 1)


def pts(sec, *p):
    """A curve through (time, value) points, straight between them."""
    x, y = zip(*p)
    return np.interp(T(sec), x, y)


def glide(sec, a, b, tau):
    return b + (a - b) * np.exp(-T(sec) / tau)


def phase(f, sec=None):
    f = np.full(len(T(sec)), float(f)) if np.isscalar(f) else f
    return np.cumsum(f) / SR


def sine(f, sec=None, pm=0):
    return np.sin(2 * np.pi * (phase(f, sec) + pm))


def _blep(p, dt):
    out = np.zeros_like(p)
    a = p < dt
    x = p[a] / dt[a]
    out[a] = 2 * x - x * x - 1
    b = p > 1 - dt
    x = (p[b] - 1) / dt[b]
    out[b] = x * x + 2 * x + 1
    return out


def saw(f, sec=None, start=0.0):
    f = np.full(len(T(sec)), float(f)) if np.isscalar(f) else f
    p = (np.cumsum(f) / SR + start) % 1
    return 2 * p - 1 - _blep(p, np.maximum(f / SR, 1e-6))


def pulse(f, sec=None, duty=0.5):
    f = np.full(len(T(sec)), float(f)) if np.isscalar(f) else f
    p = (np.cumsum(f) / SR) % 1
    dt = np.maximum(f / SR, 1e-6)
    return np.where(p < duty, 1.0, -1.0) + _blep(p, dt) - _blep((p + 1 - duty) % 1, dt)


def fm(f, ratio, index, sec=None):
    f = np.full(len(T(sec)), float(f)) if np.isscalar(f) else f
    return np.sin(2 * np.pi * phase(f) + index * np.sin(2 * np.pi * phase(f * ratio)))


def white(sec):
    return rng.uniform(-1, 1, len(T(sec)))


def brown(sec):
    x = lfilter([1], [1, -0.985], white(sec))
    return x / (np.abs(x).max() + 1e-9)


def _bq(kind, f, q):
    w = 2 * np.pi * min(max(f, 15), SR * 0.45) / SR
    c, a = np.cos(w), np.sin(w) / (2 * q)
    if kind == 'lp':
        b = np.array([(1 - c) / 2, 1 - c, (1 - c) / 2])
    elif kind == 'hp':
        b = np.array([(1 + c) / 2, -(1 + c), (1 + c) / 2])
    else:
        b = np.array([a, 0, -a])
    return b / (1 + a), np.array([1, -2 * c / (1 + a), (1 - a) / (1 + a)])


def filt(x, kind, f, q=0.707):
    """A two-pole filter whose frequency may move (an array as long as x)."""
    if np.isscalar(f):
        b, a = _bq(kind, f, q)
        return lfilter(b, a, x)
    out, z, n = np.empty_like(x), np.zeros(2), 32
    for i in range(0, len(x), n):
        b, a = _bq(kind, f[i], q)
        out[i:i + n], z = lfilter(b, a, x[i:i + n], zi=z)
    return out


def lp(x, f, q=0.707): return filt(x, 'lp', f, q)
def hp(x, f, q=0.707): return filt(x, 'hp', f, q)
def bp(x, f, q=2.0): return filt(x, 'bp', f, q)


def metal(sec, f, tau, n=9, spread=1.0, bright=1.0):
    """A struck piece of metal: a handful of partials that are not in tune, the high ones dying first."""
    r = np.array([1, 1.483, 2.093, 2.756, 3.391, 4.12, 5.404, 6.63, 8.21, 9.9, 11.7, 13.4])[:n]
    t, out = T(sec), 0
    for i, k in enumerate(r):
        k *= 1 + 0.03 * spread * rng.uniform(-1, 1)
        if f * k < 17000:
            out = out + np.sin(2 * np.pi * f * k * t + rng.uniform(0, 6.28)) * np.exp(-t / (tau / (1 + 0.45 * i))) * bright ** i / (1 + 0.35 * i)
    return out * np.minimum(t / 0.0006, 1) / 3


def room(x, sec, tau, wet, dark=5000, pre=0.008):
    ir = white(sec) * exp(sec, tau)
    ir = lp(ir, dark)
    ir /= np.sqrt(np.sum(ir ** 2))
    dry = np.concatenate([x, np.zeros(len(ir) + int(pre * SR))])
    w = fftconvolve(x, ir)
    dry[int(pre * SR):int(pre * SR) + len(w)] += w * wet
    return dry


def mix(*parts):
    """Layers of (sound, gain, start in seconds)."""
    parts = [p if isinstance(p, tuple) else (p, 1, 0) for p in parts]
    parts = [(p + (0,))[:3] for p in parts]
    n = max(len(s) + int(at * SR) for s, _, at in parts)
    out = np.zeros(n)
    for s, g, at in parts:
        i = int(at * SR)
        out[i:i + len(s)] += s * g
    return out


def drive(x, k):
    return np.tanh(x * k) / np.tanh(k)


def norm(x, peak=0.9):
    return x / (np.abs(x).max() + 1e-9) * peak


def fade(x, sec=0.02):
    n = min(int(sec * SR), len(x))
    x = x.copy()
    x[-n:] *= np.linspace(1, 0, n)
    return x


def trim(x, floor=0.004):
    """Cuts the silence off the end."""
    loud = np.nonzero(np.abs(x) > floor * np.abs(x).max())[0]
    return fade(x[:loud[-1] + 1], 0.03)


def flange(x, near, far, tau, taps=4):
    """Copies of the sound that slide away from it: the hollow sweep of something huge going past."""
    n, d = np.arange(len(x)), glide(len(x) / SR + 1, near, far, tau)[:len(x)] * SR
    out = x.copy()
    for k in range(1, taps + 1):
        out += (-1) ** k * 0.75 ** k * np.interp(n - k * d, n, x, left=0)
    return out


def space(x, sec, tau, wet, dark):
    """An echo without a rumble: only what is above the bass goes into it, so a dive in pitch stays clear."""
    x = fade(x, len(x) / SR * 0.35)
    send = hp(hp(x, 500), 500)
    far = room(send, sec, tau, 1.0, dark, 0.02)
    far[:len(x)] -= send
    dry = np.concatenate([x, np.zeros(int(sec * SR))])
    n = min(len(dry), len(far))
    dry[:n] += far[:n] * wet
    return dry
