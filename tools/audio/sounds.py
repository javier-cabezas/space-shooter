"""Every sound of the game, one function each, returning a mono array. docs/audio/STYLE.md says what they are after.

SOUNDS at the end lists them with how loud each one is and how many takes it has."""
from kit import *

# ---------------------------------------------------------------- Steel: the guns, and what the enemy fires

def gun(f, thump, sec=0.16):
    snap = bp(white(sec), glide(sec, 5200, 1300, 0.02), 1.2) * exp(sec, 0.022)
    zap = lp(saw(glide(sec, f * 3.2, f, 0.018)), 4200) * exp(sec, 0.035)
    low = sine(glide(sec, thump * 2.4, thump, 0.015)) * exp(sec, 0.04)
    return drive(mix((snap, 0.9), (zap, 0.5), (low, 0.5), (metal(sec, 1450, 0.03, 6), 0.45)), 1.8)


def laser():
    return room(gun(310, 85), 0.25, 0.06, 0.18)


def flak():
    body = mix((gun(130, 62, 0.24), 1), (lp(brown(0.24), 900) * exp(0.24, 0.06), 1.0), (metal(0.2, 620, 0.04), 0.4, 0.045))
    return room(drive(body, 1.5), 0.3, 0.08, 0.2)


def bolt():
    s = 0.22
    arc = bp(white(s) * (rng.uniform(0, 1, len(T(s))) > 0.7), 3800, 0.9) * exp(s, 0.05)
    return room(mix((arc, 1.6), (lp(saw(glide(s, 900, 170, 0.03)), 3000) * exp(s, 0.05), 0.6),
                    (sine(glide(s, 240, 80, 0.02)) * exp(s, 0.04), 0.8)), 0.3, 0.07, 0.25)


def missile():
    s = 0.75
    burn = bp(white(s), pts(s, (0, 500), (0.12, 1500), (s, 420)), 0.8) * pts(s, (0, 0), (0.06, 1), (s, 0)) ** 1.5
    return room(mix((gun(120, 60), 0.6), (burn, 1.7, 0.03)), 0.6, 0.15, 0.25)


def enemy_shot():
    s = 0.2
    return room(drive(mix((lp(pulse(glide(s, 520, 150, 0.04), duty=0.3), 1700) * exp(s, 0.05), 0.8),
                          (sine(glide(s, 210, 75, 0.03)) * exp(s, 0.05), 0.8), (bp(white(s), 900, 1) * exp(s, 0.03), 0.5)), 1.4),
                0.3, 0.07, 0.25)


def hit():
    return mix((metal(0.16, rng.uniform(1500, 1900), 0.045, 8), 0.8), (hp(white(0.03), 2200) * exp(0.03, 0.005), 0.8),
               (sine(glide(0.08, 420, 150, 0.01)) * exp(0.08, 0.015), 0.5))


def warning():
    s = 0.55
    horn = lambda f: lp(drive(saw(f, s) + saw(f * 1.012, s) + saw(f * 0.5, s), 2), 2800) * pts(s, (0, 0), (0.04, 1), (0.45, 0.9), (s, 0))
    return room(np.concatenate([horn(f) for f in (392, 294, 392, 294)]), 1.4, 0.4, 0.4, 2200)


def lancer_aim():
    """A coil winding up for as long as the line shows."""
    s = LANCER_AIM
    f = 170 * 5 ** (T(s) / s)
    coil = lp(saw(f) + saw(f * 1.01), pts(s, (0, 700), (s, 4200)), 2)
    return room(fade(coil * pts(s, (0, 0), (0.1, 0.25), (s, 1)), 0.02), 0.3, 0.08, 0.2)


def lancer_beam():
    s = 0.5
    core = lp(drive(saw(glide(s, 260, 130, 0.08)) + 0.8 * white(s), 3), glide(s, 6500, 1300, 0.12)) * exp(s, 0.16)
    return room(mix((core, 1), (metal(s, 380, 0.15, 9), 0.4)), 0.6, 0.16, 0.3, 4000)


def station():
    return room(mix((metal(0.8, 210, 0.2, 11), 1.2), (metal(0.3, 660, 0.06, 8), 0.5), (lp(white(0.1), 2500) * exp(0.1, 0.02), 0.7)),
                0.8, 0.2, 0.3, 2800)


# ---------------------------------------------------------------- Core: explosions, reactors letting go

def resonances(sec, a, b, tau, ratios, q):
    """Noise that is all pitch: a few sharp peaks sliding down together."""
    n = white(sec)
    return sum(bp(n, np.minimum(glide(sec, a, b, tau) * r, 15000), q) / (1 + 0.3 * i) for i, r in enumerate(ratios)) * 2.2


def core(sec, tau, top, end, wet, beat=(46, 7)):
    """A heavy note that dives and stutters as it runs down. No bang and no rumble: that is TNT."""
    f = glide(sec, top, end, tau * 0.95)
    voice = saw(f) + saw(f * 1.013, start=0.3) + saw(f * 0.5, start=0.6) + 0.6 * saw(f * 1.498, start=0.1)
    voice = lp(voice, glide(sec, 9000, 420, tau * 1.1), 3)
    stutter = 0.55 + 0.45 * np.sin(2 * np.pi * phase(glide(sec, *beat, tau)))
    ring = resonances(sec, top * 5, top * 1.5, tau, (1, 1.27, 1.9), 25) * exp(sec, tau * 0.7)
    zap = fm(glide(sec, 4200, 180, 0.03), 2.76, 3 * exp(sec, 0.05)) * exp(sec, 0.05)
    low = sine(f * 0.5) * exp(sec, tau)
    x = drive(mix((voice * stutter * exp(sec, tau, 0.003), 0.5), (ring, 0.5), (zap, 0.7), (low, 0.6)), 1.6)
    return space(x, 1.4, 0.35, wet, 6000)


def vary(a=0.06):
    return rng.uniform(1 - a, 1 + a)


def small_blast():
    return core(0.5, 0.13, 520 * vary(), 75 * vary(), 0.22, (60, 20))


def large_blast():
    return mix((core(1.8, 0.48, 640 * vary(), 55, 0.45), 1), (core(0.6, 0.14, 900 * vary(), 110, 0.3, (70, 25)), 0.5, 0.11))


def huge_blast():
    """A boss."""
    return mix((core(3.0, 0.95, 880, 44, 0.7, (55, 4)), 1.1), (core(1.6, 0.4, 1320, 62, 0.5), 0.5, 0.16),
               (core(1.2, 0.3, 700, 70, 0.5), 0.45, 0.5))


def firework():
    """A shell of light: the same dive, small and high, and a glitter of bells."""
    return mix((core(0.4, 0.1, 1100 * vary(), 260, 0.3, (70, 30)), 0.8),
               *[(bell(rng.integers(30, 48), 0.3, 0.05, 1.2), 0.18, 0.05 + 0.035 * i) for i in range(6)])


# ---------------------------------------------------------------- Synth: specials, rewards and menus, all in D minor or D major

def note(n):
    return 146.83 * 2 ** (n / 12)


def bell(n, sec, tau, index=2.2):
    return fm(note(n), 2.0, index * exp(sec, tau * 0.5), sec) * exp(sec, tau, 0.002) + 0.3 * sine(note(n) * 2.003, sec) * exp(sec, tau * 0.7)


def fat(f, sec=None):
    return sum(saw(f * d, sec, rng.uniform(0, 1)) for d in (0.991, 0.997, 1.0, 1.004, 1.010)) / 3


def air(x, wet=0.3):
    return room(x, 1.1, 0.28, wet, 7500, 0.015)


def tune(notes, each, tau, wet=0.4, index=2.2):
    """Bells one after another; a tuple rings together."""
    return air(mix(*[(bell(k, tau * 4, tau, index), 0.5, i * each) for i, n in enumerate(notes) for k in (n if isinstance(n, tuple) else (n,))]), wet)


def charge():
    """The Rail Lance filling up, for the second it takes."""
    s = 1.0
    ladder = np.repeat([note(n) for n in (-12, -5, 0, 7, 12, 19, 24, 31)], len(T(s)) // 8 + 1)[:len(T(s))]
    return fade(lp(fat(ladder), pts(s, (0, 500), (s, 7000)), 2.5) * pts(s, (0, 0.3), (s, 1)), 0.01)


def beam():
    s = 0.75
    body = lp(fat(glide(s, note(36), note(0), 0.05)) + fat(glide(s, note(43), note(7), 0.05)), glide(s, 12000, 900, 0.2), 2)
    return air(drive(mix((body * exp(s, 0.24), 1), (sine(glide(0.6, 300, 73, 0.03)) * exp(0.6, 0.2), 0.9)), 1.7), 0.5)


def bomb():
    """It goes off as the button is pressed, so nothing leads up to it."""
    s, tau = 2.5, 0.8
    gas = lp(white(s), glide(s, 11000, 110, tau * 0.6), 1.6) * exp(s, tau)
    growl = lp(fat(glide(s, 145, 29, tau * 0.5)), glide(s, 3200, 160, tau * 0.6), 2) * exp(s, tau * 0.8)
    burst = air(drive(mix((gas, 0.8), (growl, 0.8), (sine(glide(s, 116, 29, 0.06)) * exp(s, tau), 1.0)), 1.5), 0.8)
    return mix((burst, 1.3), (lp(fat(glide(2.0, note(24), note(-24), 0.5)), glide(2.0, 5000, 150, 0.5), 3) * exp(2.0, 0.6), 0.7))


def dome():
    """The Bulwark closing round the ship."""
    s = 0.9
    pad = lp(fat(note(0), s) + fat(note(7), s) + fat(note(12), s), pts(s, (0, 300), (0.25, 4200), (s, 500)), 2)
    return air(mix((pad * pts(s, (0, 0), (0.12, 1), (s, 0)), 0.5), (bell(24, 0.8, 0.2, 1.2), 0.4, 0.1), (sine(glide(s, 60, 110, 0.1)) * exp(s, 0.25), 0.7)), 0.45)


def dash():
    """Phase Drift: gone and back."""
    s = 0.32
    rip = flange(bp(white(s), pts(s, (0, 900), (0.14, 6500), (s, 1200)), 2.5) * pts(s, (0, 0), (0.1, 1), (s, 0)), 0.0005, 0.005, 0.1)
    return air(mix((rip, 1.2), (fm(pts(s, (0, note(12)), (0.14, note(36)), (s, note(19))), 1.41, 2.5 * exp(s, 0.12)) * exp(s, 0.12, 0.01), 0.6)), 0.4)


def shield():
    return air(mix(*[(bell(n, 0.7, 0.16, 1.2), 0.4, 0.012 * i) for i, n in enumerate((12, 19, 26, 31))],
                   (bp(white(0.5), pts(0.5, (0, 6000), (0.5, 1500)), 5) * exp(0.5, 0.12), 1.2)), 0.4)


def ready():
    chord = lp(fat(note(12), 0.6) + fat(note(19), 0.6), pts(0.6, (0, 400), (0.2, 5500), (0.6, 600)), 2)
    return air(mix((chord * pts(0.6, (0, 0), (0.03, 1), (0.6, 0)), 0.6), (bell(36, 0.6, 0.18), 0.5, 0.1)), 0.4)


def power_up():
    return tune((12, 17, 19, 24, 31), 0.055, 0.16)


def crate():
    return air(mix((sine(glide(0.3, 220, 73, 0.03)) * exp(0.3, 0.08), 0.9),
                   *[(bell(n, 0.9, 0.26, 3), 0.5, 0.1 + 0.09 * i) for i, n in enumerate((12, 16, 19, 23, 28))]), 0.45)


def level_up():
    return tune((12, 16, 19, 24, 28, (31, 36)), 0.075, 0.3)


def refuel():
    swell = lp(fat(note(5), 0.7) + fat(note(12), 0.7), pts(0.7, (0, 500), (0.3, 4500), (0.7, 800)), 2) * pts(0.7, (0, 0), (0.05, 1), (0.7, 0))
    return air(mix((swell, 0.6), *[(bell(n, 0.8, 0.22), 0.4, 0.08 + 0.07 * i) for i, n in enumerate((17, 24, 29))]), 0.45)


def alert():
    """Something is about to come down where the ship is."""
    s = 0.11
    stab = lambda: lp(fat(note(18), s) + fat(note(24), s), 3400, 2) * pts(s, (0, 0), (0.005, 1), (0.08, 0.8), (s, 0))
    return air(mix((stab(), 1), (stab(), 1, 0.15), (stab(), 1, 0.3)), 0.2)


def dock():
    return air(mix((bell(0, 0.9, 0.25, 1), 0.7), (bell(7, 0.9, 0.25, 1), 0.6, 0.14), (bell(12, 1.0, 0.3, 1), 0.6, 0.28),
                   (sine(glide(0.5, 90, 60, 0.1)) * exp(0.5, 0.12), 0.6)), 0.45)


def refused():
    s = 0.09
    buzz = lp(fat(note(-5), s) + fat(note(-4), s), 1500, 1.5) * pts(s, (0, 0), (0.005, 1), (0.07, 0.9), (s, 0))
    return air(mix((buzz, 1), (buzz, 1, 0.11)), 0.12)


def lost():
    return tune(((7, 12), (3, 10), (0, 7), (-5, 0)), 0.2, 0.42, 0.5, 1.4)


def won():
    return tune((12, 19, 24, (28, 31), (24, 31, 36)), 0.13, 0.42, 0.5)


# ---------------------------------------------------------------- Cockpit: what the pilot hears of the ship itself

def cab(x, wet=0.12):
    return room(x, 0.22, 0.045, wet, 3800, 0.003)


def beep(f, sec, soft=0.004):
    return (sine(f, sec) + 0.18 * sine(f * 3, sec)) * pts(sec, (0, 0), (soft, 1), (sec - soft * 2, 1), (sec, 0))


def hull_hit():
    """A bang through the frame, what is loose rattling, and the panel complaining."""
    bang = drive(mix((metal(0.8, 122, 0.24, 12), 1.4), (metal(0.3, 540, 0.06, 9), 0.9),
                     (sine(glide(0.5, 140, 42, 0.03)) * exp(0.5, 0.13), 1.1), (lp(white(0.15), 4200) * exp(0.15, 0.02), 1)), 2.2)
    return cab(mix((bang, 1), *[(metal(0.08, rng.uniform(1500, 3600), 0.012), 0.12, 0.1 + i * 0.035) for i in range(7)],
                   (beep(988, 0.07), 0.3, 0.3), (beep(988, 0.07), 0.3, 0.42)), 0.25)


def radio():
    """The channel opening before someone speaks."""
    s = 0.09
    hiss = bp(white(s), 1900, 1.2) * pts(s, (0, 0), (0.004, 1), (0.07, 0.7), (s, 0))
    return cab(mix((metal(0.04, 1900, 0.006, 6), 0.6), (hiss, 0.9, 0.01), (beep(1245, 0.05), 0.35, 0.1)))


# ---------------------------------------------------------------- the list

LANCER_AIM = 0.8  # seconds: World::kLancerAimSeconds

# name: (function, takes, loudness in dB). The names are those of kSoundSpecs in src/game/sound.hpp.
SOUNDS = {
    'laser': (laser, 4, -14.9), 'flak': (flak, 4, -11.9), 'bolt': (bolt, 4, -13.9), 'missile': (missile, 3, -14.9),
    'enemy_shot': (enemy_shot, 4, -18.9), 'hit': (hit, 4, -23.9), 'station': (station, 2, -9),
    'lancer_aim': (lancer_aim, 1, -17), 'lancer_beam': (lancer_beam, 2, -9.5), 'warning': (warning, 1, -8.9),
    'small_blast': (small_blast, 4, -8.4), 'large_blast': (large_blast, 3, -2.4), 'huge_blast': (huge_blast, 1, 0.5),
    'firework': (firework, 3, -11),
    'charge': (charge, 1, -12.2), 'beam': (beam, 1, -3.2), 'bomb': (bomb, 1, -0.2), 'dome': (dome, 1, -5.5), 'dash': (dash, 1, -7),
    'shield': (shield, 1, -7.2), 'ready': (ready, 1, -11.2), 'power_up': (power_up, 1, -8.2), 'crate': (crate, 1, -7.2),
    'level_up': (level_up, 1, -7), 'refuel': (refuel, 1, -8), 'catch': (lambda: tune((19, 24), 0.05, 0.09, 0.3), 1, -12),
    'gate': (lambda: tune((12, 24), 0.06, 0.12, 0.3), 1, -9), 'tick': (lambda: bell(31, 0.08, 0.02, 1), 1, -13),
    'alert': (alert, 1, -10), 'dock': (dock, 1, -8), 'won': (won, 1, -5), 'lost': (lost, 1, -6),
    'hull_hit': (hull_hit, 1, -7.9), 'radio': (radio, 1, -17),
    'menu_move': (lambda: bell(24, 0.07, 0.018, 1), 1, -14.2),
    'menu_select': (lambda: tune((19, 31), 0.05, 0.07, 0.25, 1.5), 1, -10.2),
    'menu_back': (lambda: tune((24, 12), 0.05, 0.06, 0.2, 1.2), 1, -12), 'menu_refused': (refused, 1, -12),
}
