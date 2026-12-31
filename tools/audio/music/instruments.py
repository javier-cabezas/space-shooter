"""The synthesizers and drums the music is played on."""

from synth import *

_cache = {}


def keep(fn):
    """Notes that come back are made once (four takes of each, so that they are not all the same)."""

    def g(*a, take=0, **k):
        key = (fn.__name__, a, tuple(sorted(k.items())), take % 4)
        if key not in _cache:
            _cache[key] = fn(*a, **k)
        return _cache[key]

    return g


@keep
def synbass(m, sec, cut=900, res=0.35, bite=0.09, sub=0.7):
    e = env(sec, 0.002, 0.25, 0.65, 0.05)
    n = len(e)
    f = hz(m)
    x = 0.6 * saw(f, n) + 0.5 * saw(f * 1.006, n) + 0.35 * saw(f, n, 0.5)
    x = ladder(x * 0.5, 110 + cut * np.exp(-np.arange(n) / SR / bite) + cut * 0.22, res, 1.6)
    return drive((x + sub * sine(f if m >= 33 else f, n) * 0.6) * e, 1.3)


@keep
def growl(m, sec, cut=1500, wob=0.0, k=3.0):
    """A bass that snarls: saws a little apart, driven hard."""
    e = env(sec, 0.004, 0.4, 0.8, 0.06)
    n = len(e)
    f = hz(m)
    x = saw(f, n) + saw(f * 1.011, n) + saw(f * 0.989, n) + 0.6 * saw(f * 2.003, n)
    t = np.arange(n) / SR
    fc = 220 + cut * (np.exp(-t / 0.16) * 0.75 + 0.25)
    x = ladder(drive(x * 0.33, k), fc, 0.45, 1.5)
    return (drive(hp(x, 70), 1.6) * 0.8 + 0.7 * sine(f, n)) * e


@keep
def pluck(m, sec=0.3, cut=3200, res=0.35, tau=0.07, shape=0.0):
    n = int((sec + 0.12) * SR)
    f = hz(m)
    x = saw(f, n, shape) + saw(f * 1.004, n, shape)
    x = ladder(x * 0.4, 180 + cut * np.exp(-np.arange(n) / SR / tau), res, 1.2)
    return x * decay(n / SR, tau * 2.6, 0.002)[:n]


@keep
def pad(m, sec, lo=500, hi=1900, res=0.12, a=0.5, r=0.9, cents=13):
    e = env(sec, a, 9, 0.8, r)
    n = len(e)
    x = stack(hz(m), n, 7, cents, 0.95)
    return ladder(x * 0.5, lo + (hi - lo) * np.sin(np.pi * np.clip(np.arange(n) / n, 0, 1)) ** 0.8, res) * e


@keep
def stab(m, sec=0.16, cut=3500, cents=16):
    e = env(sec, 0.002, 0.14, 0.45, 0.12)
    n = len(e)
    x = stack(hz(m), n, 7, cents, 0.9)
    return ladder(x * 0.5, 300 + cut * np.exp(-np.arange(n) / SR / 0.12), 0.25, 1.2) * e


def lead(
    notes, beat, spb, cut=3200, glide=0.045, vib=(5.2, 16, 0.25), sub=0.5, shape=0.0, legato=0.97, res=0.2, cents=9
):
    """One voice through all its notes, sliding between them. Returns (start in beats, sound)."""
    first = notes[0][0]
    end = max(b + d for b, d, *_ in notes)
    n = int(((end - first) * spb + 0.6) * SR)
    pitch = np.zeros(n)
    amp = np.zeros(n)
    fc = np.zeros(n)
    prev, off = None, -9
    for b, d, m, *_ in notes:
        i = int((b - first) * spb * SR)
        sec = d * spb * legato
        j = min(int(i + sec * SR), n)
        tied = prev is not None and b - off < 0.02
        g = np.arange(n - i) / SR
        pitch[i:] = m + ((prev - m) * np.exp(-g / (glide / 2.5)) if tied else 0)
        t = np.arange(j - i) / SR
        a = np.minimum(t / 0.012, 1) * (0.78 + 0.22 * np.exp(-t / 0.2))
        amp[i:j] = np.maximum(a, 0.7 if tied else 0) if tied else a
        k = min(n, j + int(0.16 * SR))
        amp[j:k] = amp[j - 1] * np.exp(-np.arange(k - j) / SR / 0.03)
        fc[i:] = cut * (0.55 + 0.45 * np.exp(-g / 0.25)) * (1 + 0.012 * (m - 74))
        v = vib[1] / 100 * np.clip((t - vib[2]) / 0.3, 0, 1) * np.sin(2 * np.pi * vib[0] * t)
        pitch[i:j] += v
        prev, off = m, b + d
    f = hz(pitch)
    amp = np.convolve(amp, np.ones(200) / 200, 'same')
    x = stack(f, n, 3, cents, 0.5, shape) + sub * np.stack([saw(f / 2, n, 0.5)] * 2)
    return first, ladder(x * 0.5, fc, res, 1.3) * amp


def riser(sec, lo=300, hi=7000, m=None):
    n = int(sec * SR)
    u = np.arange(n) / n
    w = np.stack([white(n), white(n)])
    x = bp(w, lo * (hi / lo) ** u, 1.6) * u**2.2
    if m is not None:
        x = x * 0.8 + ladder(stack(hz(m) * 2 ** (u * 1.0), n, 7, 18), 300 * 20**u, 0.3) * u**1.6 * 0.6
    return x * np.minimum((1 - u) / 0.01, 1)


def boom(sec=2.6, f0=95, f1=32, tau=0.8):
    n = int(sec * SR)
    t = np.arange(n) / SR
    return drive(
        np.sin(2 * np.pi * np.cumsum(f1 + (f0 - f1) * np.exp(-t / 0.09)) / SR) * np.exp(-t / tau) * 1.2
        + 0.25 * lp(white(n), 900) * np.exp(-t / 0.12),
        1.5,
    ) * np.minimum((sec - t) / 0.05, 1)


@keep
def kick(f=48, tau=0.16, click=0.6, top=190):
    n = int(0.55 * SR)
    t = np.arange(n) / SR
    x = np.sin(2 * np.pi * np.cumsum(f + (top - f) * np.exp(-t / 0.018) + 900 * np.exp(-t / 0.0022)) / SR) * np.exp(
        -t / tau
    )
    return drive(x * 1.1 + click * hp(white(n), 1500) * np.exp(-t / 0.003) * 0.6, 1.7) * np.minimum(
        (n - np.arange(n)) / 1500, 1
    )


@keep
def clap():
    n = int(0.35 * SR)
    t = np.arange(n) / SR
    e = np.zeros(n)
    for k, d in enumerate((0, 0.011, 0.023, 0.034)):
        e += np.where(t >= d, np.exp(-(t - d) / (0.006 if k < 3 else 0.075)), 0)
    return bp(np.stack([white(n), white(n)]), 1500, 0.8) * e * 0.9


_HAT = np.array([2.0, 3.0, 4.16, 5.43, 6.79, 8.21]) * 1.7


@keep
def hat(tau=0.03, sec=None, tone=0.5):
    n = int((sec or max(tau * 6, 0.06)) * SR)
    t = np.arange(n) / SR
    m = sum(np.sign(np.sin(2 * np.pi * 235 * r * t + rng.uniform(0, 6))) for r in _HAT) / 6
    return (
        hp(m * tone + white(n) * (1 - tone), 7000, 0.8)
        * np.exp(-t / tau)
        * np.minimum((n - np.arange(n)) / 200, 1)
        * np.minimum(t / 0.0008, 1)
    )


@keep
def ride(sec=1.4, bell=0.0):
    n = int(sec * SR)
    t = np.arange(n) / SR
    r = np.random.default_rng(int(rng.integers(1e6)))
    x = (
        sum(
            np.sin(2 * np.pi * f * t + r.uniform(0, 6)) * np.exp(-t / d)
            for f, d in zip(r.uniform(2800, 13000, 110), r.uniform(0.06, 0.4, 110))
        )
        / 16
    )
    x += bell * sum(np.sin(2 * np.pi * f * t) * np.exp(-t / 0.4) for f in (820, 1370, 2240, 3170)) / 4
    return (
        (x + hp(white(n), 6000) * np.exp(-t / 0.05) * 0.5 + hp(white(n), 5000) * np.exp(-t / 0.3) * 0.16)
        * np.minimum((n - np.arange(n)) / 3000, 1)
        * 0.6
    )


@keep
def crash(sec=2.4, dark=9000):
    n = int(sec * SR)
    t = np.arange(n) / SR
    out = []
    for _ in range(2):
        r = np.random.default_rng(int(rng.integers(1e6)))
        x = (
            sum(
                np.sin(2 * np.pi * f * t + r.uniform(0, 6)) * np.exp(-t / d)
                for f, d in zip(r.uniform(500, 9000, 50), r.uniform(0.2, 0.9, 50))
            )
            / 14
        )
        out.append(x + hp(white(n), 3500) * np.exp(-t / 0.55) * 0.5)
    return lp(np.stack(out), dark) * np.minimum(t / 0.002, 1) * np.minimum((n - np.arange(n)) / 6000, 1) * 0.6


def swell(sec, dark=8000):
    n = int(sec * SR)
    u = np.arange(n) / n
    return lp(hp(np.stack([white(n), white(n)]), 2500), dark) * u**3 * np.minimum((1 - u) / 0.02, 1) * 0.5


@keep
def tom(f=110, sec=0.6, tau=0.17):
    n = int(sec * SR)
    t = np.arange(n) / SR
    x = np.sin(2 * np.pi * np.cumsum(f * (1 + 0.45 * np.exp(-t / 0.03))) / SR) * np.exp(-t / tau) + 0.35 * np.sin(
        2 * np.pi * f * 1.52 * t
    ) * np.exp(-t / (tau * 0.5))
    return drive(x + bp(white(n), 1800, 0.7) * np.exp(-t / 0.008) * 0.8, 1.3) * np.minimum((n - np.arange(n)) / 800, 1)
