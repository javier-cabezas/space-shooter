"""The drums. A bar is 16 steps: X loud, x normal, o soft, . nothing. Every section has a groove of its own, four bars long."""

from instruments import *

V = {'X': 1.0, 'x': 0.72, 'o': 0.36, '.': 0.0}


@keep
def bk(v, f=47):
    n = int(0.5 * SR)
    t = np.arange(n) / SR
    x = np.sin(
        2 * np.pi * np.cumsum(f + (150 + 60 * v) * np.exp(-t / 0.02) + 1100 * v * np.exp(-t / 0.002)) / SR
    ) * np.exp(-t / 0.15)
    x += bp(white(n), 3200, 0.8) * np.exp(-t / 0.004) * 0.9 * v + bp(white(n), 380, 0.9) * np.exp(-t / 0.03) * 0.4
    return drive(x * 1.1, 1.9) * np.minimum((n - np.arange(n)) / 1500, 1)


@keep
def sn(v, f=182, tail=0.13):
    """Skin, wires and a layer of air; a soft one is mostly skin."""
    n = int(0.42 * SR)
    t = np.arange(n) / SR
    b = f * (1 + 0.4 * v * np.exp(-t / 0.009))
    x = (
        np.sin(2 * np.pi * np.cumsum(b) / SR) * np.exp(-t / 0.065)
        + 0.55 * np.sin(2 * np.pi * np.cumsum(b * 1.79) / SR) * np.exp(-t / 0.04)
        + 0.25 * np.sin(2 * np.pi * np.cumsum(b * 2.7) / SR) * np.exp(-t / 0.025)
    )
    w = (
        lp(hp(white(n), 900 + 500 * v), 3000 + 5500 * v) * np.exp(-t / (0.05 + tail * v))
        + bp(white(n), 4800, 0.8) * np.exp(-t / 0.007) * v
    )
    return drive(x * 0.7 + w * (0.35 + 0.4 * v), 1.2 + 0.6 * v) * np.minimum((n - np.arange(n)) / 800, 1)


@keep
def hh(v, tau=0.024):
    return lp(hat(tau, tone=0.35 + 0.2 * v, take=int(rng.integers(4))), 6500 + 9000 * v)


@keep
def shaker(v):
    n = int(0.09 * SR)
    t = np.arange(n) / SR
    return bp(white(n), 6800, 0.9) * np.minimum(t / 0.018, 1) * np.exp(-np.maximum(t - 0.018, 0) / 0.018)


@keep
def iron(f, tau=0.12, v=1.0):
    """Struck iron, kept low so that it isn't taken for a shot that lands."""
    n = int(tau * 6 * SR)
    t = np.arange(n) / SR
    x = 0
    for i, r in enumerate((1, 1.483, 2.093, 2.756, 3.391, 4.12)):
        x = x + np.sin(2 * np.pi * f * r * (1 + 0.01 * rng.uniform(-1, 1)) * t + rng.uniform(0, 6)) * np.exp(
            -t / (tau / (1 + 0.6 * i))
        ) / (1 + 0.5 * i)
    return drive(lp(x * 0.5 + bp(white(n), 1200, 0.8) * np.exp(-t / 0.006) * 0.7, 2600), 1.6) * np.minimum(
        (n - np.arange(n)) / 400, 1
    )


@keep
def tm(f, v=1.0):
    n = int(0.6 * SR)
    t = np.arange(n) / SR
    x = np.sin(2 * np.pi * np.cumsum(f * (1 + 0.5 * v * np.exp(-t / 0.028))) / SR) * np.exp(-t / 0.19) + 0.35 * np.sin(
        2 * np.pi * f * 1.52 * t
    ) * np.exp(-t / 0.08)
    return drive(x + bp(white(n), 1700, 0.7) * np.exp(-t / 0.008) * 0.9 * v, 1.5) * np.minimum(
        (n - np.arange(n)) / 800, 1
    )


@keep
def steam(v):
    n = int(0.22 * SR)
    t = np.arange(n) / SR
    return bp(white(n), 5200, 0.6) * np.minimum(t / 0.03, 1) * np.exp(-t / 0.07)


@keep
def blip(f):
    n = int(0.12 * SR)
    t = np.arange(n) / SR
    return np.sin(2 * np.pi * np.cumsum(f * (1 + 3 * np.exp(-t / 0.012))) / SR) * np.exp(-t / 0.03)


def hits(s, track, q, pattern, make, gain=1.0, pan=0.0, loose=0.0025, late=0.0, lag=0.0):
    for k, c in enumerate(pattern):
        v = V[c]
        if v:
            v *= rng.uniform(0.9, 1.06)
            x = make(round(min(v, 1), 1), k)
            s.add(
                track,
                q + k / 4,
                x,
                gain * v,
                pan if np.isscalar(pan) else pan[k % len(pan)],
                late=(lag if k % 2 else 0) + late + rng.normal(0, loose),
            )
            if track == 'kick':
                s.kicks.append(s.at(q + k / 4))


TOMS = {'a': 82, 'b': 104, 'c': 132, 'd': 168, 'e': 205}


def toms(s, q, pattern, gain=1.0):
    """Letters from the lowest drum, a, to the highest, e; capitals are loud."""
    for k, c in enumerate(pattern):
        if c != '.':
            i = 'abcde'.index(c.lower())
            s.add(
                'toms',
                q + k / 4,
                tm(TOMS[c.lower()], take=k),
                gain * (1.0 if c.isupper() else 0.6) * rng.uniform(0.92, 1.05),
                -0.6 + 0.3 * i,
                late=rng.normal(0, 0.003),
            )


def bar(s, q, g, b, swing=0.0):
    """One bar of groove g, the b-th of its phrase."""
    at = lambda k: g[k][b % len(g[k])] if k in g else ''
    lag = swing * s.spb
    hits(s, 'kick', q, at('k'), lambda v, k: bk(v, g.get('kf', 47), take=k), lag=lag)
    hits(s, 'snare', q, at('s'), lambda v, k: sn(v, g.get('sf', 182), g.get('tail', 0.13), take=k), late=0.002, lag=lag)
    hits(s, 'clap', q, at('c'), lambda v, k: clap(take=k), 0.9, late=0.004)
    hits(s, 'hats', q, at('h'), lambda v, k: hh(v, 0.016 + 0.014 * v, take=k), 1, 0.28, lag=lag)
    hits(s, 'hats', q, at('o'), lambda v, k: hh(v, 0.11, take=k), 1.1, 0.28, lag=lag)
    hits(s, 'shaker', q, at('sh'), lambda v, k: shaker(v, take=k), 1, -0.45, lag=lag)
    hits(s, 'ride', q, at('r'), lambda v, k: ride(0.9, 0.3 * (v > 0.8), take=k), 1, -0.35)
    hits(s, 'iron', q, at('i1'), lambda v, k: iron(330, 0.09, take=k), 1, 0.55)
    hits(s, 'iron', q, at('i2'), lambda v, k: iron(215, 0.16, take=k), 1, -0.55)
    hits(s, 'iron', q, at('i3'), lambda v, k: iron(495, 0.05, take=k), 0.8, (-0.7, 0.7, 0.3))
    hits(s, 'steam', q, at('st'), lambda v, k: steam(v, take=k), 1, -0.3)
    hits(s, 'blips', q, at('z'), lambda v, k: blip((587, 440, 880)[k % 3], take=k), 1, (0.6, -0.6, 0.2))
    if 't' in g:
        toms(s, q, at('t'))


FILLS = [
    lambda s, q: (
        hits(s, 'snare', q, '........x.xoX.xx', lambda v, k: sn(v, 182, take=k)),
        hits(s, 'kick', q, 'X..x..X.......x.', lambda v, k: bk(v, take=k)),
        toms(s, q, '..........D.C.BA'),
    ),
    lambda s, q: (
        hits(s, 'snare', q, '....X..o', lambda v, k: sn(v, take=k)),
        hits(s, 'kick', q, 'X..x......X.....', lambda v, k: bk(v, take=k)),
        [
            s.add('snare', q + 2 + i / 8, sn(round(0.3 + 0.042 * i, 1), take=i), 0.3 + 0.042 * i, late=0)
            for i in range(16)
        ],
    ),
    lambda s, q: (
        hits(s, 'kick', q, 'X.xX..x...', lambda v, k: bk(v, take=k)),
        hits(s, 'snare', q, '....X..o.X', lambda v, k: sn(v, take=k)),
        s.add('fx', q + 2.6, swell(1.4 * s.spb), 0.8),
    ),  # and then nothing
    lambda s, q: (
        hits(s, 'kick', q, 'X.....X.........', lambda v, k: bk(v, take=k)),
        hits(s, 'snare', q, '....X...........', lambda v, k: sn(v, take=k)),
        [toms_at(s, q + 2 + i / 6, 'EEDDCCDCCBBA'[i], i) for i in range(12)],
    ),  # in threes
    lambda s, q: (
        hits(s, 'kick', q, 'X.x..x.X..x.X.X.', lambda v, k: bk(v, take=k)),
        hits(s, 'snare', q, '.x.xX.x.xX.x.X.X', lambda v, k: sn(v * 0.9, take=k)),
        hits(s, 'iron', q, 'x..x..x..x..x..x', lambda v, k: iron(260 + 12 * k, 0.1, take=k), 0.8),
    ),
    lambda s, q: (
        toms(s, q, 'A.aBa.bAC.cBD.eE'),
        hits(s, 'kick', q, 'X...X...X...X...', lambda v, k: bk(v, take=k)),
        hits(s, 'snare', q, '....x.......X.X.', lambda v, k: sn(v, take=k)),
    ),
]


def toms_at(s, b, c, k):
    s.add('toms', b, tm(TOMS[c.lower()], take=k), 0.65 + 0.03 * k, -0.6 + 0.3 * 'abcde'.index(c.lower()))


def play_kit(s, plan, swing=0.0):
    """Plays a plan such as FLIGHT_PLAN."""
    for b0, n, g, half, end in plan:
        for b in range(n):
            q = (b0 + b) * 4
            f = end if b == n - 1 else half if n == 8 and b == 3 else None
            if f is None:
                bar(s, q, g, b, swing)
                continue
            quiet = {k: v for k, v in g.items() if k in ('h', 'sh', 'r', 'i1', 'i2', 'i3', 'kf', 'sf')}
            cut = {k: ([p[:8] + '.' * 8 for p in v] if isinstance(v, list) else v) for k, v in quiet.items()}
            bar(s, q, cut, b, swing)
            FILLS[f](s, q)


# Under the flight: a drummer's syncopated breakbeat.
BREAKS = dict(
    intro=dict(
        k=['X...............', 'X.........x.....', 'X.....x...X.....', 'X..x..x...X..x..'],
        h=['..o...o...o...o.', '..x.o.x...x.o.x.', 'x.ooo.x.x.ooo.x.', 'x.oox.oox.oox.oo'],
        s=['................', '............o...', '.......o....x..o', '....x..o.o..X...'],
    ),
    a=dict(
        k=['X..x..X...X.....', 'X..x......X..x..', 'X.....X..xX.....', 'X.x...X...X..xx.'],
        s=['....X..o.o..X...', '....X..o....X..o', '....X..o.o..X.o.', '....X.o..o.oX..x'],
        h=['x.oxx.o.x.oxx.ox', 'x.oxx.oxx.o.x.ox', 'x.oxx.o.x.oxxoox', 'xoo.x.oxx.oxx.o.'],
        o=['......x.........', '..........x.....', '......x.......x.', '...x..........x.'],
        sh=['..o...o...o...o.'],
    ),
    a2=dict(
        k=['X..x..X.x.X.....', 'X.x...x...X..x.x', 'X..x..X...x.X...', 'X..X..x..xX...x.'],
        s=['....X..o.o..X..o', '....X..x.o..X.o.', '.o..X..o.o.oX...', '....X..o.xo.X.xo'],
        c=['....x.......x...', '....x.......x..o'],
        r=['x...x...x...x...', 'x...x...x...x.x.'],
        h=['..xo..xo..xo..xo', 'o.xo..xoo.xo..xx'],
        o=['..............x.', '......x.........'],
        sh=['xoxoxoxoxoxoxoxo'],
        z=['................', '..........o..o..', '................', '...o..o.........'],
    ),
    b=dict(
        k=['X...X..xX...X...', 'X...X...X..xX.x.', 'X..xX...X...X..x', 'X...X.x.X..xX...'],
        s=['....X.......X...', '....X..o....X..o', '....X.......X.o.', '....X..o.o..X...'],
        c=['....X.......X...'],
        o=['..x...x...x...x.'],
        r=['X...x...X...x...'],
        sh=['xooxxooxxooxxoox'],
        t=['.............b.a', '......c..b......', '...........c.ba.', '..d..c..........'],
    ),
    c=dict(
        k=['X.........x.....', 'X......x..x.....', 'X.........x..x..', 'X......x..X.....'],
        s=['........X.......', '........X......o', '........X..o....', '........X..o.x.x'],
        h=['x...o...x...o...', 'x...o.o.x...o.oo'],
        i2=['......o.........', '..............o.'],
        sh=['..o...o...o...o.'],
    ),
)


def threes(shift):
    """Iron in threes against the four of the beat."""
    return ''.join('x' if (k + shift) % 3 == 0 else '.' for k in range(16))


# Against the boss: a hard beat, rolling toms and struck iron.
MACHINES = dict(
    a=dict(
        k=['X..X..X.X..X..X.', 'X..X..X.X..xX...', 'X..X..X.X..X..xx', 'X.xX..X.X.x.X.x.'],
        s=['....X.......X...', '....X.......X..o'],
        i1=['..x..x....x..x..', '.x..x..x.x..x..x'],
        i2=['X.......X.......', 'X.......X.....x.'],
        t=['a.aa.a.aa.aa.ab.', 'a.aa.a.ab.ba.bc.'],
        kf=43,
        sf=165,
    ),
    b=dict(
        k=['X..X..X.X..X..X.', 'X.xX..X.X..X..X.', 'X..X.xX.X..X..Xx', 'X..X..X.X.xX.xX.'],
        s=['....X.......X...', '....X..o....X..x', '....X.......X.o.', '....X.x..o..X.xx'],
        c=['....X.......X...'],
        i1=[threes(0), threes(2), threes(1)],
        i3=['x.o.x.o.x.o.x.o.', 'x.o.x.oox.o.xoo.'],
        st=['..x...x...x...x.'],
        t=['A.aa.a.aB.bb.b.b', 'A.aa.a.aC.cb.b.a', 'A.aa.b.bA.aa.c.d'],
        kf=43,
        sf=165,
    ),
    c=dict(
        k=['X.........X.....', 'X..x......X.....', 'X.........X..x..', 'X..x..x...X.....'],
        s=['........X.......', '........X.......', '........X.....o.', '........X..x.x.x'],
        c=['........X.......'],
        i2=['X..x..x...x..x..', 'X.....x..x......'],
        i1=[threes(1), threes(0), threes(2)],
        st=['....x.......x...'],
        t=['............c.b.', '..............aa', '....d.c.....b.a.', '...........a.bcd'],
        kf=40,
        sf=150,
        tail=0.22,
    ),
    d=dict(
        k=['X.xX..X.X.xX..X.', 'X..X.xX.X..XX.X.', 'X.xX..X.X..X.xX.', 'X.XX..XxX.xX.xXx'],
        s=['....X..o....X..o', '....X.......X.xo', '.o..X..o....X...', '....X..x.o..X.xx'],
        c=['....X.......X...', '....X.......X..x'],
        r=['X...X...X...X...'],
        i1=[threes(2), threes(1), threes(0)],
        i2=['X.......x.......', 'X.....x.....x...'],
        o=['..x...x...x...x.'],
        t=['A.aB.aA.cB.aA.bC', 'A.aA.bB.aA.aC.cB', 'A.bA.aD.cB.bA.aa'],
        kf=43,
        sf=165,
    ),
)


def turned(g, k):
    """The same groove with its bars in another order, for the second time round."""
    return {n: (v[k % len(v) :] + v[: k % len(v)] if isinstance(v, list) else v) for n, v in g.items()}


# (first bar, bars, groove, fill at the half or None, fill at the end or None)
FLIGHT_PLAN = [
    (0, 4, BREAKS['intro'], None, 0),
    (4, 8, BREAKS['a'], 2, 1),
    (12, 8, BREAKS['a2'], 0, 3),
    (20, 8, BREAKS['b'], 5, 2),
    (28, 4, BREAKS['c'], None, 1),
    (32, 4, turned(BREAKS['c'], 1), None, 5),
    (36, 8, turned(BREAKS['a2'], 2), 2, 4),
    (44, 8, turned(BREAKS['b'], 1), 3, 0),
    (52, 8, {**turned(BREAKS['a2'], 1), **{k: turned(BREAKS['a'], 3)[k] for k in ('k', 's')}}, 4, 5),
    (60, 4, BREAKS['c'], None, 1),
]
BOSS_PLAN = [
    (0, 8, MACHINES['a'], 0, 5),
    (8, 8, MACHINES['b'], 2, 1),
    (16, 8, MACHINES['c'], None, 3),
    (24, 8, MACHINES['d'], 4, 2),
    (32, 8, turned(MACHINES['b'], 2), 3, 4),
    (40, 8, turned(MACHINES['c'], 1), 2, 1),
    (48, 8, turned(MACHINES['a'], 1), 5, 0),
    (56, 8, turned(MACHINES['d'], 2), 1, 5),
]

# How loud each part of the kit is (LUFS while it plays), and its echoes.
DRUMS = {
    'kick': -15,
    'snare': -18.5,
    'clap': -26,
    'hats': -30,
    'shaker': -32,
    'ride': -31,
    'iron': -25.5,
    'steam': -33,
    'blips': -31,
    'toms': -20,
}


def drum_levels(s, **more):
    return {k: v for k, v in {**DRUMS, **more}.items() if k in s.tracks}


DRUM_WET = {
    'snare': [('gate', -6), ('plate', -13)],
    'clap': [('plate', -8)],
    'toms': [('gate', -5), ('plate', -14)],
    'iron': [('plate', -6), ('hall', -12)],
    'hats': [('plate', -16)],
    'blips': [('ping', -4)],
    'steam': [('plate', -10)],
    'ride': [('plate', -14)],
}


def make_room(s):
    """Takes the drums down where the guns are heard."""
    for k in ('snare', 'clap', 'iron', 'hats', 'steam', 'ride', 'shaker'):
        if k in s.tracks:
            s.tracks[k] = peak(s.tracks[k], 3000, -9, 0.6)
