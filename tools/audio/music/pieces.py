"""The pieces: what is played, by whom and how loud."""

from drums import *


def bars(text):
    return text.split()


def balance(s, levels, wet=None, pump=None, rooms=None):
    """Sets every track to its loudness (LUFS while it plays), adds echoes, and sums them.
    wet: track -> list of (kind, amount in dB below the track); pump: track -> how far the kick pushes it down."""
    pump, wet = pump or {}, wet or {}
    miss = set(s.tracks) - set(levels)
    assert not miss, miss
    out = np.zeros((2, s.n))
    send = {}
    for k, x in s.tracks.items():
        x = x * db(levels[k] - lufs(x))
        if k in pump:
            x = x * s.pump(pump[k])
        out += x
        for kind, g in wet.get(k, []):
            send.setdefault(kind, np.zeros((2, s.n)))
            send[kind] += x * db(g)
    for kind, x in send.items():
        out += rooms[kind](x)
    return out


# The echoes; the last two go with the tempo of the flight and of the boss.
ROOMS = dict(
    hall=lambda x: room(x, 2.4, 5500, 0.02, 250),
    plate=lambda x: room(x, 1.1, 7000, 0.008, 300, 2),
    gate=lambda x: room(x, 0.45, 6000, 0.004, 250, 3),
    ping=lambda x: echo(x, 60 / 124 * 0.75, 0.45, 3200),
    pong=lambda x: echo(x, 60 / 140 * 0.75, 0.4, 2800),
)

CHORDS = {
    'D5': 'D3 A3 D4 E4 A4',
    'Bb': 'Bb2 F3 A3 D4 F4',
    'C': 'C3 G3 C4 D4 G4',
    'F': 'F3 A3 C4 G4 A4',
    'Gm': 'G2 D3 Bb3 F4 A4',
    'Asus': 'A2 E3 A3 D4 E4',
    'A': 'A2 E3 A3 C#4 E4',
    'Dm': 'D3 A3 D4 F4 A4',
    'Eb': 'Eb3 Bb3 Eb4 G4 Bb4',
    'D': 'D3 A3 D4 F#4 A4',
}
CH = {k: [midi(n) for n in v.split()] for k, v in CHORDS.items()}

ROOT = {'D5': 38, 'Dm': 38, 'D': 38, 'Bb': 34, 'C': 36, 'F': 41, 'Gm': 43, 'Asus': 33, 'A': 33, 'Eb': 39}

THEME = (
    'A4:1.5 D5:1.5 E5:1 | F5:1.5 E5:.5 D5:1 A4:1 | D5:1.5 F5:1.5 G5:1 | E5:3 C5:1 | '
    'A5:2 G5:.5 F5:.5 E5:1 | F5:1.5 C5:1.5 F5:1 | G5:1.5 F5:.5 D5:1 Bb4:1 | A4:2 C#5:1 E5:1'
)

HIGH = (
    'D5:1.5 F5:1.5 A5:1 | G5:2 E5:1 C5:1 | D5:1.5 A5:1.5 G5:1 | F5:3 C5:1 | '
    'D5:1.5 F5:1.5 Bb5:1 | A5:1 G5:1 E5:2 | E5:2 D5:2 | D5:3 -:1'
)


def victory():
    """A boss is beaten, or a mission won: up to D major. After eight beats the flight's music may take over."""
    s = Song(124, 3, tail=3)
    for q, c, d in ((0, 'Bb', 1.5), (1.5, 'C', 1.5), (3, 'D', 6)):
        for m in CH[c]:
            s.add('stab', q, stab(m + 12, d * s.spb * 0.9, 4200))
            s.add('pad', q, pad(m, d * s.spb, 900, 2600, a=0.02), 0.7)
        s.add('bass', q, synbass(ROOT[c], d * s.spb * 0.9, 1200), 1)
        s.kick(q, kick())
        s.add('crash', q, crash(take=int(q)), 0.5 + 0.5 * (c == 'D'))
    for i, n in enumerate((62, 66, 69, 74, 76, 81, 86, 88)):
        s.add('arp', 3 + i / 4, pluck(n, 0.2, 4000), 1, 0.5 * (-1) ** i)
    for i in range(4):
        s.add('toms', 2 + i / 4, tom(200 - 30 * i, take=i), 0.8)
    b, x = lead(line('F5:1.5 G5:1.5 A5:.5 D6:5'), 0, s.spb, 4200)
    s.add('lead', b, x)
    return s, balance(
        s,
        dict(kick=-18, crash=-24, stab=-19, pad=-21, bass=-18, arp=-22, toms=-22, lead=-16),
        dict(
            stab=[('hall', -7)],
            pad=[('hall', -7)],
            arp=[('ping', -5)],
            lead=[('ping', -8), ('hall', -7)],
            toms=[('gate', -5)],
        ),
        {},
        ROOMS,
    )


def boss_warning():
    """The three seconds of the boss's warning."""
    s = Song(140, 1.75, tail=2)
    s.add('boom', 0, boom(3))
    s.add('fx', 0, riser(7 * s.spb, 200, 6000, 50))
    for k in range(7):
        s.kick(k, kick(42, 0.2), 0.6 + 0.06 * k)
    for k in range(4):
        s.add('growl', k * 2 if k < 3 else 6, growl(38 if k % 2 == 0 else 39, 0.5, 1200), 1)
    for i in range(8):
        s.add('toms', 5 + i / 4, tom(100 + 14 * i, take=i), 0.4 + 0.08 * i, 0)
    return s, balance(
        s,
        dict(boom=-19, fx=-23, kick=-19, growl=-19, toms=-21),
        dict(growl=[('hall', -8)], toms=[('gate', -5)]),
        {},
        ROOMS,
    )


# Where the tune stays long on a B flat, the chords leave out the A beside it.
CLEAN = {**CH, 'Bb': [midi(n) for n in 'Bb2 F3 Bb3 D4 F4'.split()], 'Gm': [midi(n) for n in 'G2 D3 G3 Bb3 D4'.split()]}


def flight():
    """Waves of enemies: a sequencer that never stops, a breakbeat and a big lead. A calm of eight bars in the middle."""
    s = Song(124, 64)
    one = bars('D5 D5 Bb C  D5 D5 Bb C D5 F Gm A  D5 D5 Bb C D5 F Gm A  Bb C Dm F Bb C D5 D5  Gm Bb F Asus')
    two = bars('D5 D5 Gm Gm  D5 D5 Bb C D5 F Gm A  Bb C Dm F Bb C D5 D5  D5 D5 Bb C D5 F Gm A  Gm Bb F Asus')
    arps = ([0, 2, 4, 3, 2, 4, 1, 3, 2, 4, 3, 1, 4, 2, 3, 4], [4, 2, 3, 1, 4, 2, 0, 3, 4, 3, 1, 2, 4, 1, 3, 2])
    walks = (
        (0, 0, 12, 0, 0, 0, 12, 0, 0, 0, 12, 0, 0, 0, 12, 0),
        (0, 0, 12, 0, 0, 12, 0, 0, 12, 0, 0, 12, 0, 0, 7, 12),
        (0, None, 0, 12, None, 0, 0, None, 12, 0, None, 0, 7, None, 12, 10),
    )
    for b, c in enumerate(one + two):
        q = b * 4
        r = ROOT[c]
        r = r if r >= 36 else r + 12 if r < 34 else r
        calm = 28 <= b < 36 or b >= 60
        big = 20 <= b < 28 or 44 <= b < 52
        w = walks[2 if big else b % 2]
        for k in range(16):
            if calm and k % 2 or w[k] is None:
                continue
            s.add(
                'bass',
                q + k / 4,
                synbass(r + w[k], 0.18 if calm else 0.09, 700 if b < 4 or calm else 1100, take=k),
                1.0 if k % 4 else 0.85,
            )
        for k, i in enumerate(arps[b >= 32]):
            if (b < 2 or 32 <= b < 34) and k % 2:
                continue
            s.add(
                'arp',
                q + k / 4,
                pluck(CH[c][i] + 12, 0.12, 1500 + 1700 * (0.5 - 0.5 * np.cos(2 * np.pi * b / 16)) // 100 * 100, take=k),
                0.75 + 0.25 * (k % 4 == 0),
                0.5 * np.sin(k * 1.3),
            )
        for m in CH[c][1:]:
            s.add('pad', q, pad(m, 4 * s.spb, 500, 1300 if b < 12 else 1900), 0.5)
        if 12 <= b < 28 or 44 <= b < 60:
            for k in (0, 0.75, 1.5, 2.5, 3.25) if big else ((0, 1.5, 3) if b % 2 == 0 else (0.5, 1.5, 2.75)):
                for m in CH[c][2:]:
                    s.add('stab', q + k, stab(m + 12, 0.12, 2600), 0.5)
    H = {74: 69, 76: 72, 77: 74, 79: 74, 81: 77, 72: 67, 70: 67, 69: 65, 73: 69}
    for at, text, cut, two_ in (
        (16, THEME, 2700, False),
        (48, THEME, 3600, True),
        (80, HIGH, 4200, False),
        (144, THEME, 3200, False),
        (176, HIGH, 4200, True),
        (208, THEME, 4000, True),
    ):
        n = line(text, at)
        b, x = lead(n, 0, s.spb, cut)
        s.add('lead', b, x)
        if two_:
            b, x = lead([(p, d, H.get(m, m - 5), g) for p, d, m, g in n], 0, s.spb, 2400)
            s.add('lead2', b, x)
    for at in (112, 240):
        b, x = lead(line('A4:2 D5:2 | F5:3 D5:1 | C5:2 A4:2 | D5:2 E5:2', at), 0, s.spb, 1900)
        s.add('lead', b, x, 0.8)
    b, x = lead(line('D4:1 A4:1 E5:2 | -:4 | D4:1 A4:1 F5:2 | E5:2 D5:2', 128), 0, s.spb, 1500)
    s.add('lead', b, x, 0.75)
    play_kit(s, FLIGHT_PLAN, 0.012)
    for b in (4, 12, 20, 28, 36, 44, 52, 60):
        s.add('crash', b * 4, crash(take=b // 4), 0.7)
    for b in (3, 19, 35, 43):
        s.add('fx', b * 4, riser(4 * s.spb, m=50))
    for b in (30, 62):
        s.add('fx', b * 4, riser(8 * s.spb, m=50))
    make_room(s)
    L = drum_levels(s, bass=-17, arp=-23, pad=-23, stab=-24, lead=-15.5, lead2=-22, crash=-27, fx=-27)
    return s, balance(
        s,
        L,
        {
            **{k: v for k, v in DRUM_WET.items() if k in s.tracks},
            **dict(
                arp=[('ping', -6), ('hall', -10)],
                pad=[('hall', -8)],
                stab=[('ping', -8), ('plate', -8)],
                lead=[('ping', -9), ('hall', -9)],
                lead2=[('hall', -7)],
                crash=[('hall', -10)],
            ),
        },
        dict(bass=0.55, pad=0.6, arp=0.3, stab=0.45, lead=0.12),
        ROOMS,
    )


def boss():
    """A growling riff over rolling toms and struck iron. Two of its sections go at half speed."""
    s = Song(140, 64)
    prog = bars(
        'Dm Dm Dm Eb  Dm Dm Dm Eb  Dm Dm Bb Eb Dm F Gm A  Dm Dm Bb Bb Gm Gm Eb A  Dm Dm Bb Eb Dm F Gm A '
        'Dm Dm Bb Eb Dm F Gm A  Gm Gm Dm Dm Bb Bb Eb A  Dm Eb Dm Eb Dm Eb F A  Dm Dm Bb Eb Dm F Gm A'
    )
    riffs = (
        {0: 0, 1: 0, 3: 0, 4: 1, 6: 0, 8: 0, 9: 0, 11: 0, 12: 3, 14: 1, 15: 0},
        {0: 0, 2: 0, 3: 0, 6: 3, 8: 0, 10: 1, 11: 0, 14: -2, 15: -1},
        {0: 0, 1: 0, 3: 0, 5: 0, 6: 5, 7: 3, 8: 0, 10: 0, 12: 1, 13: 0, 15: 0},
    )
    for b, c in enumerate(prog):
        q = b * 4
        r = ROOT[c]
        r = r - 12 if r > 40 else r
        slow = 16 <= b < 24 or 40 <= b < 48
        if slow:
            s.add('growl', q, growl(r, 1.9 * s.spb, 2200), 1)
            s.add('growl', q + 2.5, growl(r, 1.2 * s.spb, 1600), 0.9)
        else:
            for k, i in riffs[(b // 8 + (b % 4 == 3)) % 3].items():
                minor = c in ('Dm', 'Gm', 'A')
                s.add(
                    'growl',
                    q + k / 4,
                    growl(r + (i if minor else (0 if abs(i) < 3 else 2)), 0.09, 1500 if b < 8 else 2100, take=k),
                    1.0 if k in (0, 4, 8, 12) else 0.8,
                )
        for k in range(16):
            i = (0, 2, 3, 2, 4, 2, 3, 1)[(k + b // 8) % 8]
            s.add(
                'arp',
                q + k / 4,
                pluck(CLEAN[c][i] + 12, 0.08, 2200 if slow else 3000, 0.5, 0.05, take=k),
                1 if k % 3 == 0 else 0.55,
                0.6 * (-1) ** k,
            )
        if b >= 8:
            for m in CLEAN[c][1:]:
                s.add('pad', q, pad(m, 4 * s.spb, 600, 2300 if slow else 1500), 0.5)
        if not slow:
            for k in ((0.75, 1.5, 2.75), (0.75, 1.5, 3, 3.5), (0.75, 2.25), (0, 1.5, 2.75))[b % 4]:
                for m in (62, 63, 69) if c == 'Dm' and (b < 8 or 48 <= b < 56) else CLEAN[c][2:]:
                    s.add('stab', q + k, stab(m + (12 if m < 66 else 0), 0.09, 3200), 0.5)
    tune = (
        'A4:1.5 Bb4:1.5 A4:1 | F4:1.5 G4:.5 A4:2 | A4:1.5 Bb4:1.5 D5:1 | Eb5:3 D5:1 | '
        'D5:1.5 E5:1.5 D5:1 | C5:1.5 A4:.5 C5:2 | Bb4:1.5 A4:1.5 G4:1 | A4:3 C#5:1'
    )
    for at, up in ((32, 0), (96, 12), (128, 0), (224, 12)):
        n = line(tune, at)
        b, x = lead(n, 0, s.spb, 3800 if up else 3000, shape=0.35, sub=0.7)
        s.add('lead', b, x)
        if up:
            b, x = lead([(p, d, m + 12, g) for p, d, m, g in n], 0, s.spb, 3200)
            s.add('lead', b, x, 0.55)
    for at, t in (
        (64, 'D5:4 | E5:2 F5:2 | D5:4 | Bb4:2 D5:2 | G5:4 | F5:2 D5:2 | Eb5:4 | E5:2 C#5:2'),
        (160, 'G5:3 F5:1 | D5:4 | F5:3 E5:1 | D5:4 | D5:2 F5:2 | Bb5:3 A5:1 | G5:4 | E5:2 C#5:2'),
    ):
        b, x = lead(line(t, at), 0, s.spb, 2300)
        s.add('lead', b, x, 0.9)
    play_kit(s, BOSS_PLAN)
    for b in range(0, 64, 8):
        s.add('crash', b * 4, crash(take=b // 8), 0.8)
        s.add('boom', b * 4, boom())
        s.add('fx', (b + 6) * 4, riser(8 * s.spb, m=50))
    make_room(s)
    L = drum_levels(s, growl=-15.5, arp=-24.5, pad=-24, stab=-22, lead=-16, crash=-26, boom=-22, fx=-27)
    return s, balance(
        s,
        L,
        {
            **{k: v for k, v in DRUM_WET.items() if k in s.tracks},
            **dict(
                arp=[('pong', -8)],
                pad=[('hall', -8)],
                stab=[('pong', -8), ('plate', -8)],
                lead=[('pong', -10), ('hall', -9)],
                crash=[('hall', -10)],
            ),
        },
        dict(growl=0.5, pad=0.5, arp=0.25, stab=0.35, lead=0.1),
        ROOMS,
    )


def hum(sec):
    """The ship's systems and the air in the hangar."""
    n = int(sec * SR)
    t = np.arange(n) / SR
    x = sum(
        g * np.sin(2 * np.pi * f * t + p)
        for f, g, p in ((36.7, 0.8, 0), (73.4, 1, 1), (110.1, 0.35, 2), (146.8, 0.2, 0.5))
    ) * (0.85 + 0.15 * np.sin(2 * np.pi * t / 7.7))
    air_ = np.stack([lp(bp(white(n), 260, 0.6), 700), lp(bp(white(n), 290, 0.6), 700)]) * (
        0.7 + 0.3 * np.sin(2 * np.pi * t / 11 + np.array([[0], [2]]))
    )
    return np.stack([x, x]) * 0.4 + air_ * 1.2


def ambience(s, sec):
    x = hum(sec)
    f = int(0.4 * SR)
    x[:, :f] *= np.linspace(0, 1, f)
    x[:, -f:] *= np.linspace(1, 0, f)
    s.add('hum', 0, x)


def hangar():
    """The crew at work: a slow heavy groove of struck iron, steam and a low growl, at half the flight's speed."""
    s = Song(124, 24)
    prog = bars('D5 D5 D5 D5 Bb Bb Gm Asus  D5 D5 F F Bb Bb Gm Asus  D5 D5 D5 D5 Bb C D5 D5')
    I2 = ['x.......x.....o.', '....o.....x.....', 'x.....o...x.....', '..o...x.....o.x.']
    I1 = [threes(0), '......x.....o...', threes(2), '..o..........x..']
    for b, c in enumerate(prog):
        q = b * 4
        r = ROOT[c]
        r = r + 12 if r < 34 else r
        for k, i, d in ((0, 0, 0.5), (1.5, 0, 0.3), (2, 12, 0.2), (3, 7 if b % 2 else 0, 0.5)):
            s.add('growl', q + k, growl(r + i, d, 520, take=int(k * 2)), 0.9 if k else 1)
        for m in CLEAN[c][1:4]:
            s.add('pad', q, pad(m, 4 * s.spb, 240, 800, 0.1, 0.8, 1.2), 0.5)
        g = dict(
            k=['X.........x.....', 'X.....x.........', 'X.........x..x..', 'X..x............'],
            s=['........x.......', '........x......o', '........x.......', '........x..o..o.'],
            i1=I1,
            i2=I2,
            st=['............x...', '....x...........', '................', '..........x.....'],
            h=['..o...o...o...o.', '..o...oo..o...o.'],
            t=['................', '................', '..............ab', '...........c.b.a'],
            kf=42,
            sf=140,
        )
        if b >= 2:
            bar(s, q, g, b)
        else:
            bar(s, q, {k: v for k, v in g.items() if k in ('i1', 'i2', 'st', 'k', 'kf')}, b)
        if b % 4 == 1:
            for m in CLEAN[c][2:]:
                s.add('stab', q + 1.5, stab(m, 0.2, 1100), 0.5)
    b, x = lead(
        line(
            'D4:2 A4:2 | E5:3 -:1 | -:4 | D4:1 F4:1 A4:2 | Bb4:3 A4:1 | F4:4 | G4:2 Bb4:2 | A4:4 | '
            'D4:2 A4:2 | E5:4 | F5:2 E5:1 C5:1 | A4:4 | Bb4:2 D5:2 | F5:3 D5:1 | D5:2 Bb4:2 | A4:3 E4:1 | '
            'D4:2 A4:2 | E5:4 | -:4 | D4:1 F4:1 A4:2 | Bb4:2 D5:2 | C5:2 G4:2 | D5:4'
        ),
        0,
        s.spb,
        1100,
        0.07,
        shape=0.35,
        sub=0.7,
    )
    s.add('lead', b, x)
    ambience(s, s.len / SR)
    L = {
        'growl': -18.5,
        'pad': -22,
        'stab': -26,
        'lead': -19,
        'hum': -27,
        'kick': -19,
        'snare': -23,
        'iron': -23,
        'steam': -31,
        'hats': -34,
        'toms': -25,
    }
    return s, balance(
        s,
        L,
        dict(
            iron=[('hall', -3)],
            snare=[('hall', -7)],
            steam=[('hall', -5)],
            toms=[('hall', -7)],
            lead=[('hall', -5), ('ping', -9)],
            pad=[('hall', -7)],
            stab=[('ping', -3), ('hall', -5)],
        ),
        dict(growl=0.3, pad=0.3),
        ROOMS,
    )


def defeat():
    """The run is lost: the flight's tune sinks to a low D and stays there."""
    s = Song(124, 4, tail=3)
    for q, c, d in ((0, 'Bb', 4), (4, 'Gm', 4), (8, 'Asus', 3), (11, 'Dm', 5)):
        r = ROOT[c] if c != 'Gm' else ROOT[c] - 12
        for m in CLEAN[c][:4]:
            s.add('pad', q, pad(m, d * s.spb, 260, 1000 - 40 * q, a=0.12, r=1.4), 0.5)
        s.add('growl', q, growl(r if r > 32 else r + 12, d * s.spb * 0.9, 700 - 25 * q), 1)
    s.add('boom', 0, boom(3))
    s.add('boom', 11, boom(3), 0.8)
    for i, q in enumerate((0, 4, 8, 11)):
        s.kick(q, kick(42, 0.2, take=i), 1 - 0.1 * i)
    for i in range(4):
        s.add('toms', 10 + i / 4, tom(150 - 22 * i, take=i), 0.5 + 0.08 * i, 0.3 - 0.2 * i)
    b, x = lead(line('D5:1.5 C5:1.5 A4:1 | Bb4:1.5 A4:1.5 G4:1 | A4:1.5 E4:1.5 D4:5'), 0, s.spb, 1700, 0.08, sub=0.6)
    s.add('lead', b, x)
    return s, balance(
        s,
        dict(pad=-20, growl=-20, boom=-21, kick=-21, toms=-24, lead=-17),
        dict(
            pad=[('hall', -7)],
            toms=[('gate', -5), ('hall', -9)],
            lead=[('ping', -9), ('hall', -5)],
            boom=[('hall', -14)],
        ),
        dict(pad=0.3),
        ROOMS,
    )


# What the game has: how to make each piece, whether it goes round, how loud it is (LUFS), and the seed of its noise.
PIECES = {
    'hangar': (hangar, True, -23, 1730),
    'flight': (flight, True, -23.5, 1968),
    'boss_warning': (boss_warning, False, -24, 993),
    'boss': (boss, True, -23, 1977),
    'victory': (victory, False, -20.5, 887),
    'defeat': (defeat, False, -21.5, 1),
}
